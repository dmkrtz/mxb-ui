// Fixed structure constants that are NOT read from the code (item layout, types).
// Addresses and dialog offsets are resolved by sigs.h at runtime. The item layout is checked
// for plausibility at runtime (LayoutPlausible in htmlui.cpp) before the HTML takes over.
// Origin: Ghidra analysis, see Documentation\MXBIKES-HTMLUI-ANALYSIS.md
#pragma once
#include <stdint.h>

namespace off {
// Page table: entries of 0x28 bytes {char* name, enter(), mid(), leave(), int flags}, ID = index + 1
static const uint32_t PAGE_ENTRY = 0x28;

// Dialog: +0x008 char name[], +0x040 Item* items[100]
// Item:   +0x00 int handle, +0x04 char name[52], +0x38 int type, +0x3C int hidden,
//         +0x40 int disabled, +0x44 int hover, +0x48 tooltip, +0x68 guide, +0x88 void* sub
// Button-Sub: +0xE4 float rect[4], +0x1D8 char text[100], +0x23C char textid[52]
// Text-Sub:   +0x00 float rect[4], +0x6C  char text[100], +0xD0  char textid[52]
enum ItemType {
    IT_BUTTON = 1, IT_TAB = 2, IT_SPIN = 3, IT_SLIDER = 4, IT_CHECKBOX = 5, IT_RADIO = 6,
    IT_EDITBOX = 7, IT_LIST = 8, IT_PULL = 9, IT_TEXT = 10, IT_BITMAP = 11, IT_DARKBOX = 12
};
// Dialog callback messages: 1 created, 2 destroyed, 3 shown, 4 covered, 5 per frame,
// 6 Esc, 7 Enter, 8 (key), 9 button click (confirmed). 10..18 checkbox/radio/edit/spin/tab/pull/list
// (mapping not yet confirmed, phase 2). 0x14 = guide event.
}
