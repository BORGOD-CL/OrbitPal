#pragma once
void coachInit();
void coachShow(int from);   // 0=boot 后→P0；1=设置入口→回设置
void coachShowOnce();       // 每次上电仅首 boot 后展示一次
bool coachActive();
void coachHide();
bool coachCompleted();
