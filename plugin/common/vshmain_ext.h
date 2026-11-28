// SPDX-License-Identifier: GPL-3.0-or-later
// The VSH's vshmain_ext library, as the launcher imports it by NID (its stubs/ exports.yml):
// vsh::ContentInfo, the XMB's info panel by a focused row, whose texts and images are its parts.

#ifndef OWNS_VSHMAIN_EXT_H
#define OWNS_VSHMAIN_EXT_H

/**
 * vsh::ContentInfo's constructor, on 0x104 bytes of the VSH's heap, as explore_plugin makes its
 * own (0x73bf4): its flags 0x100, and the pages it lays its widgets on.
 */
void ContentInfo_ctor(void *info, int flags, void *back_page, void *front_page);
/**
 * vshmain_ext_6646C4AF, which the NID lists leave unnamed: deletes a panel, its widgets too while
 * its pages are still there, as explore_plugin deletes its own (0x73b38).
 */
void ContentInfo_Destroy(void *info, int pages_alive);
/** vsh::ContentInfo::SetLayout: which content's arrangement the panel takes. */
void ContentInfo_SetLayout(void *info, int layout);
/** vsh::ContentInfo::SetText: a part's text from a VSH std::wstring, which it copies. */
void ContentInfo_SetText(void *info, const void *text, int part);
/** vsh::ContentInfo::SetTexture: a part's image from a paf surface reference; a NULL one clears. */
void ContentInfo_SetTexture(void *info, const void *surface, int part);
/** vsh::ContentInfo::Home: puts the panel back in its place over a time, after a delay. */
void ContentInfo_Home(void *info, float milliseconds, float delay);
/** vsh::ContentInfo::Show: fades the panel in over a time, after a delay. */
void ContentInfo_Show(void *info, float milliseconds, float delay);
/** vsh::ContentInfo::Hide: fades the panel out over a time, after a delay. */
void ContentInfo_Hide(void *info, float milliseconds, float delay);
/**
 * vsh::ContentInfo::Menu: moves the panel aside, dimmed, for the options menu over its row, over a
 * time, after a delay.
 */
void ContentInfo_Menu(void *info, float milliseconds, float delay);

#endif
