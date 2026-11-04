/* 只替代GUI触摸输入硬件边界，不替代被测触摸业务。 */
#ifndef GUI_STUB_H
#define GUI_STUB_H

typedef struct
{
    int x, y;
    unsigned char Pressed, Layer;
} GUI_PID_STATE;

void GUI_TOUCH_StoreStateEx(const GUI_PID_STATE *s);
#endif
