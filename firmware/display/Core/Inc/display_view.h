/* GUIBuilder只提供控件ID，绘图和事件处理集中在独立页面绑定层。 */
#ifndef DISPLAY_VIEW_H
#define DISPLAY_VIEW_H
#include "DIALOG.h"
#include "scope_core.h"

typedef struct
{
    int graph[2];
    int legend[5];
    int status, time;
    int vpp[2];
    int check[5];
    int pwm, footer;
    /* 测量详情与保存按钮，显式映射GUIBuilder生成的符号ID。 */
    int measure, save;
} DisplayViewIds;

/* 由WindowDLG的初始化USER区调用；仅允许GUI任务创建和刷新控件。 */
void Display_ViewInit(WM_HWIN window, const DisplayViewIds *ids);
/* 由父窗口USER区转交通知；内部抑制程序回填导致的重复控制。 */
void Display_ViewNotify(WM_MESSAGE *message);
extern volatile uint32_t display_view_events, display_view_frames;
#endif
