#!/usr/bin/env node
"use strict";

/**
 * 手动通知浏览器刷新（可选功能）。
 * 使用前需要先启动 tools/dev-server.js。
 *
 * 用法：
 *   node tools/sync-once.js
 *   PORT=5501 node tools/sync-once.js
 */

const PORT = Number(process.env.PORT) || 5500;
const url = `http://127.0.0.1:${PORT}/__sync`;

fetch(url)
  .then(res => {
    if (!res.ok) throw new Error("HTTP " + res.status);
    return res.text();
  })
  .then(text => console.log(text.trim()))
  .catch(() => {
    console.error("未连接到网页同步服务器。");
    console.error("请先运行“网页实时同步：启动并打开浏览器”任务，或执行：");
    console.error("  node tools/dev-server.js --open");
    process.exitCode = 1;
  });
