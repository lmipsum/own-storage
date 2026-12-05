// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "app/Notice.h"
#include "sync/LocalStorage.h"
#include "sync/SaveBrowser.h"
#include "sync/SyncDisplay.h"

#include <string>
#include <vector>

/** What the XMB asks of saves, as the plugin's pages leave it. */
enum class XmbBatchAction
{
    CopyToUser,
    CopyToUsb,
    Delete,
    /** The logged-in user's own saves go to the cloud. */
    Upload,
};

/** Saves in the cloud, or the user's to go there, one or several, and what to do with them. */
struct XmbBatch
{
    XmbBatchAction action;
    /** Where a copy goes: a user's 8 digits, or a USB device's 3; empty for the others. */
    std::string destination;
    /** The save folders' names, in the order the user's list has them; never empty. */
    std::vector<std::string> names;
    /** Of an upload's names, those the user chose on the XMB to replace the cloud's save of. */
    std::vector<std::string> overwrites;
};

/**
 * Reads an action for saves as the action file holds it. Anything else is refused whole,
 * so that nothing but a save folder of the cloud's is ever acted on: a first line of another form,
 * no name, a name that a save folder cannot have, such as one with a path in it, a name twice, or
 * the mark of a save to replace (xmbOverwriteMark) in another action than an upload.
 * @param action the action file's content
 * @param batch receives the action
 * @return false when the action is not one for saves, or is refused
 */
bool ReadXmbBatch(const std::string &action, XmbBatch &batch);

/**
 * Where a copy's saves go: the user's savedata, or the USB device's PS3/SAVEDATA, made when it is
 * not there yet.
 * @param storage the console's disks
 * @param batch a copy
 * @return the directory; empty when the user or the device is not there
 */
std::string MakeCopySavedata(LocalStorage &storage, const XmbBatch &batch);

/**
 * Copies saves from the cloud as the Saved Data Utility copies several: one progress bar under
 * the system's "Copying... Please wait.", which the back button asks to stop with the system's
 * question; a save that is refused is told and the rest go on, while an error, or a USB device that
 * is full, stops the copy where it is.
 * @param browser the saves in the cloud, listed already
 * @param names the saves, in turn
 * @param place where they go; an empty savedata is a place that is not there
 * @param display what the user sees of it
 * @param copied receives whether a save was copied; may be null
 * @return "Copy completed." once every save had its turn and one was copied; empty when none was,
 *         or a dialog told how it ended
 */
Notice CopyXmbSaves(SaveBrowser &browser, const std::vector<std::string> &names,
                    const CopyPlace &place, BarDisplay &display, bool *copied = nullptr);

/**
 * Copies the logged-in user's saves to the cloud, as the user picked them on the XMB, as
 * CopyXmbSaves() copies the other way: one bar under the system's "Copying... Please wait.", the
 * same question on the back button, a copy-protected save refused and the rest going on, and an
 * error, a save gone from the console among them, stopping the copy where it is. A save the cloud
 * has under the name is replaced when the user chose so on the XMB, else refused as the system
 * refuses one; the app's own save is refused too.
 * @param browser the saves in the cloud, listed already
 * @param names the saves, in turn
 * @param overwrites those of them the user chose to replace the cloud's save of
 * @param display what the user sees of it
 * @param uploaded receives whether a save went to the cloud; may be null
 * @return "Copy completed." once every save had its turn and one went; empty when none did, or a
 *         dialog told how it ended
 */
Notice UploadXmbSaves(SaveBrowser &browser, const std::vector<std::string> &names,
                      const std::vector<std::string> &overwrites, BarDisplay &display,
                      bool *uploaded = nullptr);

/**
 * Moves saves to the Drive trash, as the user confirmed on the XMB for one save, a game folder's
 * or those picked in Delete Multiple, under the system's "Deleting... Please wait." and its bar; a
 * save the console has too is kept, as the next sync would upload it again, and one the cloud no
 * longer has counts as deleted unless the console has it. The back button stops it after the save
 * in hand, without a question, and an error stops it at once with the system's error, as the Saved
 * Data Utility's does.
 * @param browser the saves in the cloud, listed already
 * @param names the saves
 * @param display what the user sees of it
 * @param changed receives whether a save left the cloud, or had left it already, which the XMB's
 *        lists then show; may be null
 * @return the system's "Delete completed." when every save went; else what came of those the
 *         console has, a line each; empty when the user stopped it or an error ended it
 */
Notice DeleteXmbSaves(SaveBrowser &browser, const std::vector<std::string> &names,
                      BarDisplay &display, bool *changed = nullptr);
