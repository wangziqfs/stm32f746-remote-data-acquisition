/* 仅替换外部emWin控件接口；测试执行真实页面/后台/协议代码。 */
#ifndef VIEW_DIALOG_H
#define VIEW_DIALOG_H
#include <stdint.h>
typedef int WM_HWIN;
typedef int GRAPH_DATA_Handle;
typedef int GRAPH_SCALE_Handle;
typedef unsigned GUI_COLOR;
typedef int16_t I16;

typedef struct
{
    I16 x, y;
} GUI_POINT;

typedef struct
{
    int dummy;
} GUI_FONT;

typedef struct
{
    WM_HWIN hWin, hWinSrc;
    int MsgId;

    union
    {
        int v;
    } Data;
} WM_MESSAGE;

#define WM_NOTIFY_PARENT 1
#define WM_NOTIFICATION_CLICKED 2
#define WM_NOTIFICATION_RELEASED 3
#define WM_NOTIFICATION_MOVED_OUT 4
#define WM_NOTIFICATION_VALUE_CHANGED 5
#define WM_NOTIFICATION_SEL_CHANGED 6
#define GUI_BLACK 0u
#define GUI_WHITE 0xffffffu
#define GUI_LIGHTGRAY 0xc0c0c0u
#define GUI_DARKGRAY 0x404040u
#define GUI_RED 0x0000ffu
#define GUI_DARKGREEN 0x008000u
#define GUI_YELLOW 0x00ffffu
#define GUI_CYAN 0xffff00u
#define GUI_GREEN 0x00ff00u
#define GUI_MAGENTA 0xff00ffu
#define GUI_ORANGE 0x00a5ffu
#define GUI_TA_LEFT 0
#define GUI_TA_RIGHT 1
#define GUI_TA_VCENTER 2
#define GRAPH_CI_BK 0
#define GRAPH_CI_BORDER 1
#define GRAPH_CI_GRID 3
#define GRAPH_SCALE_CF_VERTICAL 1
#define GUI_FONT_13_ASCII ((const GUI_FONT *)13)
#define GUI_FONT_16_ASCII ((const GUI_FONT *)16)
WM_HWIN WM_GetDialogItem(WM_HWIN, int);
int WM_GetId(WM_HWIN);
int WM_GetWindowSizeX(WM_HWIN);
int WM_GetWindowSizeY(WM_HWIN);
/* 新增保存请求要求下一次完整重绘。 */
void WM_InvalidateWindow(WM_HWIN);
void WM_SetSize(WM_HWIN, int, int);
void WM_EnableWindow(WM_HWIN);
void WM_DisableWindow(WM_HWIN);
void WINDOW_SetBkColor(WM_HWIN, GUI_COLOR);
void TEXT_SetText(WM_HWIN, const char *);
void TEXT_SetFont(WM_HWIN, const GUI_FONT *);
void TEXT_SetTextColor(WM_HWIN, GUI_COLOR);
void TEXT_SetBkColor(WM_HWIN, GUI_COLOR);
void TEXT_SetTextAlign(WM_HWIN, int);
void CHECKBOX_SetFont(WM_HWIN, const GUI_FONT *);
void CHECKBOX_SetBkColor(WM_HWIN, GUI_COLOR);
void CHECKBOX_SetTextColor(WM_HWIN, GUI_COLOR);
void CHECKBOX_SetState(WM_HWIN, unsigned);
void DROPDOWN_SetFont(WM_HWIN, const GUI_FONT *);
int DROPDOWN_SetListHeight(WM_HWIN, unsigned);
void DROPDOWN_SetSel(WM_HWIN, int);
int DROPDOWN_GetSel(WM_HWIN);
void BUTTON_SetFont(WM_HWIN, const GUI_FONT *);
void GRAPH_SetBorder(WM_HWIN, unsigned, unsigned, unsigned, unsigned);
GUI_COLOR GRAPH_SetColor(WM_HWIN, GUI_COLOR, unsigned);
unsigned GRAPH_SetGridVis(WM_HWIN, unsigned);
unsigned GRAPH_SetGridDistX(WM_HWIN, unsigned);
unsigned GRAPH_SetGridDistY(WM_HWIN, unsigned);
GRAPH_DATA_Handle GRAPH_DATA_XY_Create(GUI_COLOR, unsigned, const GUI_POINT *, unsigned);
void GRAPH_AttachData(WM_HWIN, GRAPH_DATA_Handle);
unsigned GRAPH_DATA_XY_SetPointVis(GRAPH_DATA_Handle, unsigned);
void GRAPH_DATA_XY_Clear(GRAPH_DATA_Handle);
void GRAPH_DATA_XY_AddPoint(GRAPH_DATA_Handle, GUI_POINT *);
GRAPH_SCALE_Handle GRAPH_SCALE_Create(int, int, unsigned, unsigned);
float GRAPH_SCALE_SetFactor(GRAPH_SCALE_Handle, float);
int GRAPH_SCALE_SetNumDecs(GRAPH_SCALE_Handle, int);
GUI_COLOR GRAPH_SCALE_SetTextColor(GRAPH_SCALE_Handle, GUI_COLOR);
const GUI_FONT *GRAPH_SCALE_SetFont(GRAPH_SCALE_Handle, const GUI_FONT *);
void GRAPH_AttachScale(WM_HWIN, GRAPH_SCALE_Handle);
#endif
