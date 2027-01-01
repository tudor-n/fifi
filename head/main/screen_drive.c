// The Drive screen: tap for steps. Not built yet, only its place in the menu.
#include "sheets.h"

static void open_drive(void) { sheet_new(&SCREEN_DRIVE, FACE_MENU); }

const screen_t SCREEN_DRIVE = {.open = open_drive};
