#!/usr/bin/env node
"use strict";

/**
 * 图书借阅管理系统 · 网页版开发同步服务器
 *
 * 作用：
 *   1) 用 http://127.0.0.1:5500 打开 index.html（而不是 file://）；
 *   2) 监听 index.html / css / js 文件，VS Code 保存后通知浏览器自动刷新；
 *   3) 所有页面共享 data/library-system-data.json：在任一页面添加的书目、
 *      借阅记录等会保存到该文件，并通知其他页面刷新；
 *   4) 页面右下角显示同步状态，点击可手动刷新；
 *   5) 提供 /__sync 接口，供 VS Code 任务手动触发刷新。
 *
 * 用法：
 *   node tools/dev-server.js          仅启动服务器
 *   node tools/dev-server.js --open   启动并自动打开默认浏览器
 *   PORT=5501 node tools/dev-server.js 指定端口
 *
 * 说明：同步脚本只在服务器返回页面时临时注入，不会写入 index.html。
 */

const http = require("http");
const fs = require("fs");
const path = require("path");
const { exec } = require("child_process");
const { pathToFileURL } = require("url");

const ROOT = path.resolve(__dirname, "..");
const PORT = Number(process.env.PORT) || 5500;
const OPEN = process.argv.includes("--open");
const LIVE_EXTS = new Set([".html", ".htm", ".css", ".js"]);
const DATA_FILE = process.env.LIB_DATA_FILE
  ? path.resolve(process.env.LIB_DATA_FILE)
  : path.join(ROOT, "data", "library-system-data.json");
const DATA_DIR = path.dirname(DATA_FILE);
const clients = new Map();   // SSE 连接 -> 客户端ID
let version = Date.now();    // 文件或共享数据版本号
let lastSender = null;       // 最近一次数据写入的客户端ID（用于排除自己）

const MIME = {
  ".html": "text/html; charset=utf-8",
  ".htm": "text/html; charset=utf-8",
  ".css": "text/css; charset=utf-8",
  ".js": "text/javascript; charset=utf-8",
  ".json": "application/json; charset=utf-8",
  ".txt": "text/plain; charset=utf-8",
  ".md": "text/plain; charset=utf-8",
  ".png": "image/png",
  ".jpg": "image/jpeg",
  ".jpeg": "image/jpeg",
  ".gif": "image/gif",
  ".svg": "image/svg+xml",
  ".ico": "image/x-icon",
};

/* ---------------- 共享数据存储（所有页面共用） ---------------- */
function validDb(obj) {
  return !!obj && typeof obj === "object" &&
    Array.isArray(obj.users) && Array.isArray(obj.resources) &&
    Array.isArray(obj.records) && Array.isArray(obj.reservations);
}

function readSharedData() {
  try {
    const obj = JSON.parse(fs.readFileSync(DATA_FILE, "utf8"));
    if (!validDb(obj)) return { exists: false, error: "共享数据格式不正确" };
    return { exists: true, data: obj };
  } catch (err) {
    if (err.code === "ENOENT") return { exists: false };
    return { exists: false, error: err.message };
  }
}

function writeSharedData(obj) {
  fs.mkdirSync(DATA_DIR, { recursive: true });
  const tmp = DATA_FILE + ".tmp-" + process.pid;
  fs.writeFileSync(tmp, JSON.stringify(obj), "utf8");
  fs.renameSync(tmp, DATA_FILE);
}

function corsHeaders() {
  return {
    "Access-Control-Allow-Origin": "*",
    "Access-Control-Allow-Methods": "GET, PUT, POST, OPTIONS",
    "Access-Control-Allow-Headers": "Content-Type",
    "Access-Control-Allow-Private-Network": "true",
    "Cache-Control": "no-store, no-cache",
  };
}

function sendJson(res, status, obj) {
  const body = Buffer.from(JSON.stringify(obj), "utf8");
  res.writeHead(status, Object.assign({
    "Content-Type": "application/json; charset=utf-8",
    "Content-Length": body.length,
  }, corsHeaders()));
  res.end(body);
}

/* ---------------- 注入浏览器的同步客户端 ---------------- */
function liveReloadScript() {
  return `
<script>
/* ===== VS Code 保存后自动同步（开发服务器注入，不写入源文件） ===== */
(function () {
  if (window.__vscodeSyncInstalled) return;
  window.__vscodeSyncInstalled = true;

  const badge = document.createElement("div");
  badge.id = "__vscode-sync-badge";
  badge.textContent = "● VS Code 同步连接中…";
  badge.title = "点击立即刷新页面";
  badge.style.cssText = [
    "position:fixed", "right:14px", "bottom:14px", "z-index:2147483647",
    "padding:7px 12px", "border-radius:999px",
    "font:12px/1.4 'Microsoft YaHei',sans-serif",
    "color:#fff", "background:#5a6270",
    "box-shadow:0 4px 14px rgba(20,30,60,.3)",
    "cursor:pointer", "user-select:none", "opacity:.92",
    "transition:background .2s"
  ].join(";");
  badge.addEventListener("click", () => location.reload());

  function mountBadge() {
    if (document.body && !document.getElementById("__vscode-sync-badge")) {
      document.body.appendChild(badge);
    }
  }
  if (document.body) mountBadge();
  else document.addEventListener("DOMContentLoaded", mountBadge);

  if (!window.EventSource) {
    badge.textContent = "● 浏览器不支持自动同步，点击刷新";
    badge.style.background = "#d64545";
    return;
  }

  const cid = window.__libClientId || "";
  const es = new EventSource("/__livereload?client=" + encodeURIComponent(cid));
  es.onopen = () => {
    badge.textContent = "● VS Code 实时同步已连接 · 点击刷新";
    badge.style.background = "#2e9e5b";
  };
  es.onerror = () => {
    badge.textContent = "● 同步连接断开，正在重连…";
    badge.style.background = "#d64545";
  };
  es.onmessage = ev => {
    if (ev.data === "reload") {
      badge.textContent = "● 检测到修改，正在刷新…";
      location.reload();
    }
  };
})();
</script>`;
}

function injectLiveReload(html) {
  const script = liveReloadScript();
  if (/<\/body>/i.test(html)) return html.replace(/<\/body>/i, script + "\n</body>");
  return html + script;
}

/* ---------------- 浏览器刷新通知 ---------------- */
function broadcast(message, excludeClientId) {
  for (const [res, id] of clients) {
    if (excludeClientId && id === excludeClientId) continue;
    try {
      res.write(`data: ${message}\n\n`);
    } catch {
      clients.delete(res);
    }
  }
}

let reloadTimer = null;
function scheduleReload(filename) {
  const ext = path.extname(filename).toLowerCase();
  if (!LIVE_EXTS.has(ext)) return;
  clearTimeout(reloadTimer);
  reloadTimer = setTimeout(() => {
    version = Date.now();   // file:// 页面通过轮询版本号发现变化
    lastSender = null;      // 代码修改：所有页面刷新
    console.log(`[同步] 检测到 ${filename} 修改，通知浏览器刷新`);
    broadcast("reload");
  }, 200);
}

/* 监听项目根目录：VS Code 保存文件时触发 */
let watcher = null;
try {
  watcher = fs.watch(ROOT, { encoding: "utf8" }, (event, filename) => {
    if (filename) scheduleReload(filename.toString());
  });
  watcher.on("error", err => console.error("[监听错误]", err.message));
} catch (err) {
  console.error("[监听错误] 无法监听项目目录:", err.message);
}

/* ---------------- HTTP 服务 ---------------- */
const server = http.createServer((req, res) => {
  const url = new URL(req.url, `http://${req.headers.host || "127.0.0.1"}`);

  // 共享数据：所有页面读写同一个 JSON 文件
  if (url.pathname === "/__data") {
    const headers = corsHeaders();
    if (req.method === "OPTIONS") {
      res.writeHead(204, headers);
      res.end();
      return;
    }
    if (req.method === "GET" || req.method === "HEAD") {
      const shared = readSharedData();
      const body = Buffer.from(JSON.stringify(shared.exists
        ? { exists: true, data: shared.data }
        : { exists: false, error: shared.error }), "utf8");
      res.writeHead(200, Object.assign({
        "Content-Type": "application/json; charset=utf-8",
        "Content-Length": body.length,
      }, headers));
      if (req.method === "HEAD") res.end();
      else res.end(body);
      return;
    }
    if (req.method === "PUT" || req.method === "POST") {
      let raw = "";
      let tooLarge = false;
      req.on("data", chunk => {
        if (tooLarge) return;
        raw += chunk;
        if (raw.length > 5 * 1024 * 1024) tooLarge = true;
      });
      req.on("end", () => {
        if (tooLarge) {
          res.writeHead(413, headers);
          res.end("Payload Too Large");
          return;
        }
        let payload;
        try {
          payload = JSON.parse(raw);
        } catch {
          sendJson(res, 400, { ok: false, error: "JSON 格式错误" });
          return;
        }
        const data = payload && payload.data;
        const clientId = (payload && typeof payload.clientId === "string") ? payload.clientId : "";
        if (!validDb(data)) {
          sendJson(res, 400, { ok: false, error: "数据格式不正确" });
          return;
        }
        try {
          writeSharedData(data);
        } catch (err) {
          sendJson(res, 500, { ok: false, error: err.message });
          return;
        }
        version = Date.now();
        lastSender = clientId;
        console.log(`[数据] 共享数据已更新${clientId ? "（来自页面 " + clientId.slice(0, 8) + "）" : ""}`);
        broadcast("reload", clientId);
        sendJson(res, 200, { ok: true, version });
      });
      return;
    }
    res.writeHead(405, headers);
    res.end("Method Not Allowed");
    return;
  }

  // file:// 页面轮询的版本号（允许跨域，保留本地文件存储）
  if (url.pathname === "/__version") {
    const headers = {
      "Content-Type": "application/json; charset=utf-8",
      "Cache-Control": "no-store, no-cache",
      "Access-Control-Allow-Origin": "*",
      "Access-Control-Allow-Private-Network": "true",
    };
    if (req.method === "OPTIONS") {
      res.writeHead(204, headers);
      res.end();
      return;
    }
    res.writeHead(200, headers);
    res.end(JSON.stringify({ version, sender: lastSender }));
    return;
  }

  // 浏览器通过 SSE 保持连接，收到 reload 即刷新（http:// 页面使用）
  if (url.pathname === "/__livereload") {
    res.writeHead(200, {
      "Content-Type": "text/event-stream; charset=utf-8",
      "Cache-Control": "no-cache, no-store",
      "Connection": "keep-alive",
      "Access-Control-Allow-Origin": "*",
      "Access-Control-Allow-Private-Network": "true",
    });
    res.write("retry: 1000\n\n");
    clients.set(res, url.searchParams.get("client") || "");
    const ping = setInterval(() => {
      try { res.write(": ping\n\n"); } catch { /* 连接已断开 */ }
    }, 15000);
    req.on("close", () => {
      clearInterval(ping);
      clients.delete(res);
    });
    return;
  }

  // 供 VS Code 任务手动触发刷新
  if (url.pathname === "/__sync") {
    version = Date.now();
    lastSender = null;
    broadcast("reload");
    res.writeHead(200, { "Content-Type": "text/plain; charset=utf-8", "Cache-Control": "no-store" });
    res.end("已通知浏览器刷新\n");
    return;
  }

  if (req.method !== "GET" && req.method !== "HEAD") {
    res.writeHead(405, { "Content-Type": "text/plain; charset=utf-8" });
    res.end("Method Not Allowed");
    return;
  }

  let urlPath;
  try {
    urlPath = decodeURIComponent(url.pathname);
  } catch {
    res.writeHead(400);
    res.end("Bad Request");
    return;
  }
  if (urlPath === "/") urlPath = "/index.html";

  // 不提供隐藏文件（.gitignore、.vscode 等），只暴露正常网页资源
  if (urlPath.replace(/\\/g, "/").split("/").some(seg => seg.startsWith("."))) {
    res.writeHead(403);
    res.end("Forbidden");
    return;
  }

  let filePath = path.resolve(ROOT, "." + urlPath);
  const rel = path.relative(ROOT, filePath);
  if (rel.startsWith("..") || path.isAbsolute(rel)) {
    res.writeHead(403);
    res.end("Forbidden");
    return;
  }

  fs.stat(filePath, (err, stat) => {
    if (!err && stat.isDirectory()) {
      filePath = path.join(filePath, "index.html");
    }
    fs.readFile(filePath, (readErr, data) => {
      if (readErr) {
        res.writeHead(404, { "Content-Type": "text/plain; charset=utf-8" });
        res.end("404 Not Found: " + urlPath);
        return;
      }
      const ext = path.extname(filePath).toLowerCase();
      let body = data;
      if (ext === ".html" || ext === ".htm") {
        body = Buffer.from(injectLiveReload(data.toString("utf8")), "utf8");
      }
      res.writeHead(200, {
        "Content-Type": MIME[ext] || "application/octet-stream",
        "Content-Length": body.length,
        "Cache-Control": "no-store, no-cache, must-revalidate",
        "Pragma": "no-cache",
        "Expires": "0",
      });
      if (req.method === "HEAD") res.end();
      else res.end(body);
    });
  });
});

function openBrowser(url) {
  let cmd;
  if (process.platform === "win32") cmd = `start "" "${url}"`;
  else if (process.platform === "darwin") cmd = `open "${url}"`;
  else cmd = `xdg-open "${url}"`;
  exec(cmd, err => {
    if (err) console.log(`无法自动打开浏览器，请手动访问: ${url}`);
  });
}

server.on("error", err => {
  if (err.code === "EADDRINUSE") {
    console.error(`[错误] 端口 ${PORT} 已被占用。`);
    console.error(`请关闭占用该端口的程序，或改用其他端口，例如: PORT=5501 node tools/dev-server.js --open`);
  } else {
    console.error("[服务器错误]", err.message);
  }
  process.exit(1);
});

server.listen(PORT, "127.0.0.1", () => {
  const url = `http://127.0.0.1:${PORT}`;
  const fileUrl = pathToFileURL(path.join(ROOT, "index.html")).href;
  const syncFileUrl = fileUrl + "?sync=1";
  console.log("==========================================");
  console.log("  图书借阅管理系统 · 网页实时同步服务器");
  console.log("==========================================");
  console.log(`  本地页面: ${syncFileUrl}`);
  console.log("            （保留浏览器中原有的本地数据）");
  console.log(`  服务器页: ${url}`);
  console.log(`  共享数据: ${DATA_FILE}`);
  console.log("            （所有页面共用；首次打开会把本地数据合并进来）");
  console.log("  同步方式: 保存代码或任一页面修改数据后，其他页面自动刷新");
  console.log("  手动同步: 点击页面右下角同步按钮，或运行“手动同步”任务");
  console.log("  停止服务: 在此终端按 Ctrl+C");
  console.log("==========================================");
  if (OPEN) openBrowser(syncFileUrl);
});

function shutdown() {
  console.log("\n[已停止] 网页同步服务器已关闭。");
  if (watcher) watcher.close();
  for (const res of clients.keys()) {
    try { res.end(); } catch { /* ignore */ }
  }
  clients.clear();
  server.close(() => process.exit(0));
  setTimeout(() => process.exit(0), 500).unref();
}
process.on("SIGINT", shutdown);
process.on("SIGTERM", shutdown);
