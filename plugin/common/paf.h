// SPDX-License-Identifier: GPL-3.0-or-later
// The VSH's paf library, as the plugin modules import it by NID (stubs/paf/exports.yml). A view is
// paf's handle of a loaded plugin; widgets are paf's objects, passed as they are.

#ifndef OWNS_PAF_H
#define OWNS_PAF_H

/** paf::View::Find: a loaded plugin's view; 0 when the plugin is not loaded. */
int View_Find(const char *name);
/** paf's plugin_GetInterface: one of a plugin's interfaces; NULL when it has none of the id. */
void *plugin_GetInterface(int view, int id);
/** paf::View::GetString: a plugin's text in the system's language, as UTF-16; NULL without it. */
const unsigned short *View_GetString(int view, const char *label);
/** paf::View::InitParam's constructor, which sets the defaults. */
void View_InitParam_ctor(void *init_param);
/**
 * Loads a plugin view, as xmb_plugin loads its plugins: paf copies the parameters before it
 * returns, loads in a job of its own, then calls on_loaded with the new view.
 */
void View_LoadAsync(const void *init_param, void *on_loaded, int no_input_lock);
/** Unloads a plugin view in paf's job, then calls on_unloaded with its name. */
void View_UnloadAsync(const char *name, void *on_unloaded, int no_input_lock);
/** Binds a view's "native:/" RCO events to handlers; the table ends with a NULL name. */
void View_SetEventHandler(int view, const void *entries);
/**
 * paf::DateTime::Format: a date and time (a CellRtcDateTime's fields) as text in a form, "%c" the
 * system's form of a date and time.
 */
int DateTime_Format(const void *date_time, unsigned short *text, unsigned int room,
                    const unsigned short *format);
/**
 * paf::View::SetInterface: one of a view's interfaces, which plugin_GetInterface gives, as
 * xmb_plugin hands paf its 'XMB2'.
 */
int View_SetInterface(int view, int id, const void *entries);
/** paf::Module::SetInterface: hands paf one of a module's interfaces. */
int Module_SetInterface(int module, int id, const void *entries);
/** Activates one of a view's pages by its name, which gives it the input. */
int View_PageActivateByName(int view, const char *page);
/**
 * paf::View::Activate: makes the view paf's active one, inactivating the previously active
 * view's active page and activating its own.
 */
void View_Activate(int view);
/** The root widget of a view's page; NULL when the view has no such page. */
void *View_PageRoot(int view, const char *page);
/** paf::PhWidget::GetChild: one of a widget's children; NULL past the last. */
void *PhWidget_GetChild(void *widget, int index);
/** paf::PhMenuList::SetSelected: moves an option menu list's cursor to a row. */
int PhMenuList_SetSelected(void *list, int index);
/** The class name PhXmList's widgets answer IsInherit with. */
const char *PhXmList_WidgetType(void);
/** The class name PhXmBar's widgets, the XMB's bar of categories, answer IsInherit with. */
const char *PhXmBar_WidgetType(void);
/** paf::PhXmBar::GetFocusedItemIndex; xmb_plugin passes -1, for the focused category's item. */
int PhXmBar_GetFocusedItemIndex(void *bar, int category);
/** paf::PhXmList::GetItemWidget: the widget of one of the list's items. */
void *PhXmList_GetItemWidget(void *list, int item);
/**
 * paf::View::PageOpen: builds one of the view's RCO pages; only the first is built as the view
 * loads. explore_plugin passes 0, 0, -1 (the view's own draw priority), 0, 0.
 * @return not the page: the console returned 0 for a page that opened; View_PageRoot tells
 *         whether it was built
 */
void *View_PageOpen(int view, const char *page, int a2, int a3, int priority, int a5, int a6);
/** paf::View::PageClose: closes one of the view's pages, which destroys its widgets. */
int View_PageClose(int view, const char *page);
/** paf::View::PageActivate(void *): activates a page by its node, as View +0x180 keeps it. */
void View_PageActivatePage(int view, void *page);
/** paf::View::FindWidget: a widget of the view's open pages by its RCO name; NULL without it. */
void *View_FindWidget(int view, const char *name);
/** paf::PhWidget::SetFocus: gives a widget the input focus; explore_plugin uses mode 2. */
void PhWidget_SetFocus(void *widget, void *event, unsigned int mode);
/** paf's operator new, which explore_plugin allocates its widgets with. */
void *paf_new(unsigned int size);
/** paf::PhInfoList's constructor: the list of label and value rows, as a child of a widget. */
void PhInfoList_ctor(void *list, void *parent, void *appear);
/** paf::PhInfoList::Create: makes the list's rows; explore_plugin passes 0.0f as the value. */
int PhInfoList_Create(void *list, int rows, float value);
/** paf::PhCheckBox's constructor: a check box as a child of a widget. */
void PhCheckBox_ctor(void *box, void *parent, void *appear);
/** paf::PhCheckBox::Create: makes the box's parts. */
int PhCheckBox_Create(void *box);
/** paf::PhCheckBox::SetCheck: ticks or clears the box, with the system's animation or at once. */
int PhCheckBox_SetCheck(void *box, int checked, int animate);
/** The class name PhCheckBox's widgets answer IsInherit with. */
const char *PhCheckBox_WidgetType(void);
/** paf::PhButton's constructor: a button as a child of a widget, with an appearance. */
void PhButton_ctor(void *button, void *parent, void *appear);
/** The class name PhButton's widgets answer IsInherit with. */
const char *PhButton_WidgetType(void);
/**
 * Constructs the appearance ps3_savedata_plugin hands a row's button (its 0x1373c: 0x114 bytes from
 * operator new, then this with 0, 0 and 0); its name in paf is not known.
 */
void paf_appear_ctor(void *appear, int zero, int zero_too, int zero_three);
/**
 * paf::View::GetTexture: one of a loaded plugin's RCO textures, as a surface reference whose first
 * word is the surface; 0 there when the plugin has no such texture.
 */
void View_GetTexture(void *reference, int view, const char *name);
/** paf::PhWidget::UpdateCameras: applies a change of the widget's shown flags. */
int PhWidget_UpdateCameras(void *widget);
/** paf::PhWidget::FocusGlow: puts the focus glow on a widget's text, or takes it away. */
void PhWidget_FocusGlow(void *widget, int on, int animate);
/** paf::PhXmList::SetItemAlpha: fades all of a list's items to an alpha. */
void PhXmList_SetItemAlpha(void *list, float alpha, float milliseconds, float delay);
/** paf::PhXmList::SetOtherLabelAlpha: fades the texts of every item but the focused one. */
void PhXmList_SetOtherLabelAlpha(void *list, float alpha, float milliseconds, float delay);
/**
 * A paf timer's callback: the widget whose timer it is first, the timer's data fourth, as
 * ps3_savedata_plugin's timer callbacks take them (r3, r6).
 */
typedef void (*paf_timer_callback)(void *widget, void *untraced, void *untraced_too, void *data);
/** paf_54D21B47 (PhHandler's one-shot timer, as ps3_savedata_plugin's 0x3c6c calls it). */
int PhHandler_SetTimerCB(void *handler, int id, paf_timer_callback callback, void *data,
                         float milliseconds);
/** paf_12BB8E3F (PhHandler's repeating timer, as ps3_savedata_plugin's 0x2325c calls it). */
int PhHandler_SetIntervalCB(void *handler, int id, paf_timer_callback callback, void *data,
                            float milliseconds);
/** paf::PhList::GetPartsWidget: a part's widget of a row, by (row << 16) | part; NULL if none. */
void *PhList_GetPartsWidget(void *list, int part);
/**
 * paf::PhWidget::GetPos: the widget's position as a vec4 into position (16-aligned), relative to
 * another widget or NULL, plus an offset vec4.
 */
void PhWidget_GetPos(float *position, void *widget, void *relative, const float *offset);
/** paf::PhWidget::SetPos_ontimer: moves the widget to a vec4 position, relative to NULL here. */
void PhWidget_SetPos_ontimer(void *widget, const float *position, void *relative);
/** paf::PhHandler::KillTimerCB: stops a widget's timer of an id. */
int PhHandler_KillTimerCB(void *handler, int id);
/** paf::PhHandler::IsTimerCB: whether a widget has a timer of an id. */
int PhHandler_IsTimerCB(void *handler, int id);
/** paf::PhXmItem::BlinkStart: makes an item's focus image pulse, as a list's focused row's does. */
void PhXmItem_BlinkStart(void *item, float milliseconds);
/** paf::PhXmItem::BlinkEnd: stops an item's pulse. */
void PhXmItem_BlinkEnd(void *item, float milliseconds);
/** paf::PhText::ReleaseSurface: drops a text's drawn lines, so that a new size lays it out anew. */
void PhText_ReleaseSurface(void *text);
/** paf::PhText::GetVisibleLines: how many of a laid-out text's lines its box shows. */
float PhText_GetVisibleLines(const void *text);
/** paf::PhText::GetLineCount: how many lines a laid-out text has. */
unsigned int PhText_GetLineCount(const void *text);
/** paf::PhXmItem's constructor: an XMB item, icon and texts, as a child of a widget. */
void PhXmItem_ctor(void *item, void *parent, void *appear);
/**
 * paf::PhXmItem::IconSize: sizes the item's icon; x, y and z are layout metric words, as the
 * layout setters take them, and offset a vec4.
 */
int PhXmItem_IconSize(void *item, const float *offset, float offset_x, float offset_y, int x, int y,
                      int z);
/**
 * paf_F3BA0BD0, which the NID lists leave unnamed: hands flags to the widget's object at +0xf0,
 * when it has one.
 */
void PhWidget_SetObjectFlags(void *widget, int flags);
/**
 * paf_8ABAE2F3, which the NID lists leave unnamed: a textured plane's constructor, as the Saved
 * Data Utility makes its thumbnail's stack (0x25210: 0x290 bytes from paf_new, a parent, NULL).
 */
void PhPlane_ctor(void *plane, void *parent, void *appear);
/** paf::PhWidget::ReorderChildren: moves a child in its parent's drawing order next to another. */
int PhWidget_ReorderChildren(void *parent, const void *child, const void *next_to, int flags);

/** paf::Image::Open: decodes an image file on a heap (a malloc_state); NULL when it could not. */
void *Image_Open(const char *path, void *heap, int format, unsigned int extra_a,
                 unsigned int extra_b);
/** paf::Image::SetExtent: resizes the image to an extent of two ints, width and height. */
void Image_SetExtent(void *image, const int *extent, int resize);
/** paf::ImageAttr::SetDecOption: one of an image's decoding options. */
void ImageAttr_SetDecOption(void *attr, int code, int value);
/** paf::Image::ToBuffer: the image's pixels, as a pointer and a size; a NULL pointer without. */
void Image_ToBuffer(void *buffer, void *image, int whole);
/** paf::Image's destructor; Image_Open's image is deleted with vsh_delete after it. */
void Image_dtor(void *image);
/** paf::Surface's operator new. */
void *Surface_new(unsigned int size);
/** paf::Surface's constructor: a surface of a pool; its reference count starts at 0. */
void Surface_ctor(void *surface, void *pool, int width, int height, int mode, int order, int flag,
                  int layout, int count);
/** paf::SurfaceBase::PixelsToBytes: the bytes of a row of pixels of the surface. */
int SurfaceBase_PixelsToBytes(const void *surface, int pixels);
/** paf::Surface::Copy: fills the surface with pixels of a pitch. */
int Surface_Copy(void *surface, int at, const void *pixels, int order, int pitch, int rows);
/**
 * paf_C9826818 and paf_4192B349, which the NID lists leave unnamed: they lock and unlock the mutex
 * paf changes its surfaces' reference counts under.
 */
void Surface_LockReferences(void);
void Surface_UnlockReferences(void);
/** paf::GraphicsMemory::Area::AllocFromHeap: an area of graphics memory; NULL without room. */
void *GraphicsMemoryArea_AllocFromHeap(int device, int kind, unsigned int alignment,
                                       unsigned int size);
/** paf::GraphicsMemory::Area::Free. */
void GraphicsMemoryArea_Free(void *area);
/** paf_8EF81BFE, unnamed in the NID lists: paf::SurfacePool's constructor over an area. */
void SurfacePool_ctor(void *pool, void *area, int size, const char *name, int flags);

#endif
