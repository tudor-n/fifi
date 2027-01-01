// The Send her screen: her map, start points and saved lines. Not built yet, only its place in the menu.
#include "sheets.h"

static void open_send(void) { sheet_new(&SCREEN_SEND, FACE_NONE); }

const screen_t SCREEN_SEND = {.open = open_send};
