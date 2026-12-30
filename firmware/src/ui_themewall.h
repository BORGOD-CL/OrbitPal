#pragma once
void themeWallInit();
void themeWallShow();
void themeWallShowFrom(int from);  // 0=P0 长按入口 1=设置皮肤行入口
void themeWallHide();
bool themeWallActive();
void themeWallSelect(int i);
void themeWallBack();
void themeWallScrollTo(int i);
void themeWallSimClick(int i);
int themeWallCenterIndex();
void themeWallTap();
void themeWallScrollAnim(int x);
bool themeWallScrolling();
void themeWallRefresh();
