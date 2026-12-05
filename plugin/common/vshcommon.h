// SPDX-License-Identifier: GPL-3.0-or-later
// The VSH's vshcommon library, as the plugin modules import it by NID (its stubs/ exports.yml):
// vsh::OptionMenu, the side menu of the XMB's Triangle, which is one menu for the whole XMB and
// keeps the open menu's state, whichever view opened it; the system's dialogs; the screen's button
// hints; and the system's way of showing a size.

#ifndef OWNS_VSHCOMMON_H
#define OWNS_VSHCOMMON_H

#include "vsh_types.h"

/**
 * Opens a view's page as the option menu, as explore_plugin opens its "expage_menu".
 * @param planes the page's planes, one a menu level; the menu may keep the array
 * @param style explore_plugin's 0x4b4, whose meaning is not known
 * @param sized_levels explore_plugin's 1: each level sizes itself to its lists, so a level
 *        shrinks beside a child level it opens (vsh.self 0x349774, 0x34a198); the menu then shows
 *        once its lists are laid out, not at once
 * @param layout_metric explore_plugin's 0
 * @param label_type explore_plugin's 0x100
 * @param plane_count the planes' count
 * @param layout explore_plugin's NULL
 * @return 0 when it opened
 */
int OptionMenu_Open(int view, const char *page, const char *const *planes, int style,
                    int sized_levels, int layout_metric, int label_type, int plane_count,
                    void *layout);
/** Closes the option menu that a view's page shows. */
int OptionMenu_Close(int view, const char *page, void *unused);
/** Sets the open menu's row count and selected row; list_type 0 is the lower list. */
int OptionMenu_SetItemNum(int count, int list_type, int selected);
/** One of the open menu's lists: level 0 is the first; list_type 0 lower, 1 upper. */
void *OptionMenu_GetMenuList(int level, int list_type);
/**
 * Opens a child level of the open menu on another of its page's planes, as explore_plugin opens
 * its submenus: OptionMenu_Open's style, the byte it passes as Open's layout_metric, Open's label
 * type, no layout, then -1, -1.
 * @return 0 when it opened
 */
int OptionMenu_OpenChild(int view, const char *plane, int style, int layout_flag, int label_type,
                         void *layout, int a6, int a7);
/** Closes the open menu's deepest child level; 0 when it closed. */
int OptionMenu_CloseChild(int view);
/** The open menu's current level: 0 for the first. */
int OptionMenu_GetLevel(void);

/**
 * vsh::MessageDialog's open, as ps3_savedata_plugin asks its delete question: a dialog on a page's
 * widget with a text; type 0 has Yes and No. ps3_savedata_plugin passes 5, 1 and 0x64 for icon,
 * buttons and the last argument. on_answer(result, data) gets 0 for Yes; the dialog then goes by
 * itself.
 * @param text a VSH std::wstring, which the dialog copies
 * @return the dialog; NULL when it did not open
 */
void *MessageDialog_Open(void *parent, const void *text, int type, void *on_answer, int icon,
                         int buttons, void *data, int a7);
/** vsh::MessageDialog::HideDelete: takes an open dialog away. */
void MessageDialog_HideDelete(void *dialog);

/**
 * vsh::MessageDialog's open with a vertical offset, as ps3_savedata_plugin opens the message of
 * its conflict page (type 0x11, icon 0xb, no buttons, then 0 and 0x64). An offset above 0 adds as
 * much room under the text, which lifts the text by half of it; one of 0 or less adds none.
 */
void *MessageDialog_OpenAt(void *parent, const void *text, int type, void *on_answer, int icon,
                           int buttons, void *data, float offset, long a9, long a10);
/** vsh::MessageDialog::SetBgAlpha: the alpha of the dialog's dark background. */
void MessageDialog_SetBgAlpha(void *dialog, float alpha);

// vsh::ScrollText: scrolls a text that is wider than its box, as the Saved Data Utility scrolls its
// selection page's sub-title (0x25bc0: 0x50 bytes from new, constructed on the page and the text).
#define SCROLL_TEXT_BYTES 0x50
/** vshcommon_CA3CBF5D, vsh::ScrollText's constructor: the text's parent, the text, and 0. */
void ScrollText_ctor(void *scroll, void *parent, void *text, int zero);
/** vsh::ScrollText's destructor, which leaves the block to delete. */
void ScrollText_dtor(void *scroll);
/** vsh::ScrollText::Start: scrolls the text when it is wider than its box. */
void ScrollText_Start(void *scroll);
/** vsh::ScrollText::Stop: the text stands at its start again. */
void ScrollText_Stop(void *scroll);

/** Shows or hides the Back (O) hint of the screen's button navigation. */
int ShowButtonNavigation_Back(int show);
/** Shows or hides the Enter (X) hint of the screen's button navigation. */
int ShowButtonNavigation_Enter(int show);
/**
 * Sets the Enter hint's word.
 * @param returned receives the word it had, a std::wstring, which the caller frees; the system's
 *        message dialog (msgdialog_plugin, basic_plugins.sprx 0xd240) keeps it as it opens and
 *        sets it again as it closes (0xd03c)
 */
void SetButtonNavigationString_Enter(vsh_wstring *returned, const unsigned short *text);
/** Sets the Back hint's word, as SetButtonNavigationString_Enter. */
void SetButtonNavigationString_Back(vsh_wstring *returned, const unsigned short *text);
/** The system's "Enter", in its language. */
const unsigned short *GetString_Enter(void);
/** The system's "Back", in its language. */
const unsigned short *GetString_Back(void);

/**
 * vsh::FormatFileSizeString: a size given in KB as the system shows sizes, such as "1.2 MB".
 * @param text receives it, NUL-ended
 * @param units the text's room, without the NUL
 */
void FormatFileSizeString_KB(unsigned short *text, int units, unsigned int kilobytes);

#endif
