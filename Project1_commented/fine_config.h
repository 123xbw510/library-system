// =====================================================================
// 文件：fine_config.h —— 罚金配置常量
// 本文件完成的工作：集中定义整个系统的罚金费率常量（改一处全系统生效）：
//   1) 资源每日罚金费率(元/天)：
//      BOOK_FINE  图书 0.1 元/天
//      MAG_FINE   杂志 0.5 元/天
//      ELEC_FINE  电子 0.0 元/天（电子资源不罚款）
//   2) 身份罚金系数：
//      STUDENT_FINE 学生 1.0（全额）
//      TEACHER_FINE 教师 0.5（减半）
//   罚金计算公式：逾期天数 x 资源费率 x 身份系数，单本封顶20元
//   （封顶逻辑在 library.cpp 的还书/罚金查询中实现）。
// =====================================================================
#pragma once
namespace FineConfig {
    constexpr double BOOK_FINE = 0.1;      // 图书：0.1元/天
    constexpr double MAG_FINE = 0.5;       // 杂志：0.5元/天
    constexpr double ELEC_FINE = 0.0;      // 电子资源：不罚款
    constexpr double STUDENT_FINE = 1.0;   // 学生：全额罚金
    constexpr double TEACHER_FINE = 0.5;   // 教师：罚金减半
}
