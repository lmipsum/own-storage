// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/XmbPick.h"

#include "app/CloudSaveText.h"
#include "app/XmbLists.h"
#include "sync/GameName.h"
#include "sync/SaveImport.h"
#include "sync/SaveScanner.h"

#include "save_folder_name.h"

#include <algorithm>
#include <sstream>

namespace
{
/** Whether an action starts with a prefix, and the rest of it then. */
bool TakePrefix(const std::string &action, const char *prefix, std::string &rest)
{
    const std::string start(prefix);
    if (action.compare(0, start.size(), start) != 0)
    {
        return false;
    }
    rest = action.substr(start.size());
    return !rest.empty();
}

/** Whether a text is exactly a number of the digits 0 to 9. */
bool IsDigits(const std::string &text, std::size_t count)
{
    return text.size() == count &&
           std::all_of(text.begin(), text.end(), [](char c) { return c >= '0' && c <= '9'; });
}

// Where a copy goes, by its first line's digits.
const std::size_t kUserDigits = 8;
const std::size_t kUsbDigits = 3;
const char kUsbDevice[] = "/dev_usb";

// The Saved Data Utility's words for a copy and a delete: those of explore_plugin_full.rco and
// ps3_savedata_plugin.rco where they have them (msg_copying, msg_deleting, msg_deleted,
// msg_error_del, msg_error_savedata_cannot_copy, msg_error_same_savedata_cannot_copy), else in
// English in the same style.
const char kCopying[] = "Copying...\nPlease wait.";
const char kDeleting[] = "Deleting...\nPlease wait.";
const char kDeleted[] = "Delete completed.";
const char kDeleteError[] = "An error occurred during the delete operation.";
const char kCopied[] = "Copy completed.";
const char kCancelQuestion[] = "Do you want to cancel the copy operation?";
const char kCopyError[] = "An error occurred during the copy operation.";
const char kUsbFull[] = "There is not enough free space on the USB device.";
const char kNotAllowed[] = "Copying of this saved data is not allowed.";
const char kSameName[] = "The data cannot be saved. There is saved data with the same name at the "
                         "save destination.";
const unsigned int kFullBar = 100;

/**
 * Whether the user asked to stop the copy and, asked with the system's question, meant it; a No
 * goes on with the bar as it was. The question comes between saves: one half copied would be lost.
 */
bool StopAsked(BarDisplay &display)
{
    if (!display.Cancelled())
    {
        return false;
    }
    // No answer comes when the app is closing, which stops the copy too.
    if (display.AskToStop(kCancelQuestion) == Answer::No)
    {
        display.Resume();
        return false;
    }
    return true;
}

/**
 * Fills the bar to the share of the saves done.
 * @param shown how far it is filled, which it is then
 */
void FillBar(BarDisplay &display, std::size_t done, std::size_t total, unsigned int &shown)
{
    const unsigned int filled = static_cast<unsigned int>(done * kFullBar / total);
    display.AdvanceBar(filled - shown);
    shown = filled;
}

/**
 * The refusal of a save, with the save named: a copy of several goes on after it.
 * @param title the save's game's title; empty when not known
 * @param reason the system's words for why
 */
std::string Refusal(const std::string &name, const std::string &title, const char *reason)
{
    const std::string head = GameLabel(TitleId(name), title) + ":\n";
    return FitInDialog(head, name, std::string("\n\n") + reason);
}

/** The refusal of a save in the cloud, named with its game's title there. */
std::string Refusal(const SaveBrowser &browser, const std::string &name, const char *reason)
{
    return Refusal(name, browser.Save(name).texts.title, reason);
}

/**
 * Ends a copy or a delete of several saves at an error, as the Saved Data Utility ends one: the
 * error in place of the bar, then nothing more said.
 */
Notice EndWithError(BarDisplay &display, const char *error)
{
    display.ShowBarError(error);
    display.Close();
    return Result(std::string());
}

/** Tells a caller that asks whether the XMB's lists need an update. */
void SetChanged(bool *changed, bool value)
{
    if (changed != nullptr)
    {
        *changed = value;
    }
}

/**
 * Whether a save is not to replace the cloud's save of its name: the cloud has one, which the user
 * did not choose to replace, as it came after the XMB's lists were written. The user's decision:
 * it is refused with the system's same-name text and the rest go on, so that a save in the cloud
 * is never replaced unless the user was asked of it.
 */
bool RefusedOverCloudSave(const SaveBrowser &browser, const std::string &name,
                          const std::vector<std::string> &overwrites)
{
    return browser.Has(name) &&
           std::find(overwrites.begin(), overwrites.end(), name) == overwrites.end();
}
} // namespace

bool ReadXmbBatch(const std::string &action, XmbBatch &batch)
{
    std::vector<std::string> lines;
    std::istringstream text(action);
    for (std::string line; std::getline(text, line, '\n');)
    {
        lines.push_back(line);
    }
    if (lines.size() < 2)
    {
        return false;
    }
    XmbBatch read{XmbBatchAction::Delete, std::string(), {}, {}};
    if (TakePrefix(lines[0], xmbCopyToUser, read.destination) &&
        IsDigits(read.destination, kUserDigits))
    {
        read.action = XmbBatchAction::CopyToUser;
    }
    else if (TakePrefix(lines[0], xmbCopyToUsb, read.destination) &&
             IsDigits(read.destination, kUsbDigits))
    {
        read.action = XmbBatchAction::CopyToUsb;
    }
    else if (lines[0] == xmbUploadSaves)
    {
        read.action = XmbBatchAction::Upload;
    }
    else if (lines[0] != xmbDeleteSaves)
    {
        return false;
    }
    for (auto line = lines.begin() + 1; line != lines.end(); ++line)
    {
        const bool overwrite = !line->empty() && (*line)[0] == xmbOverwriteMark;
        const std::string name = overwrite ? line->substr(1) : *line;
        if ((overwrite && read.action != XmbBatchAction::Upload) ||
            !save_folder_name_valid(name.data(), name.size()) ||
            std::find(read.names.begin(), read.names.end(), name) != read.names.end())
        {
            return false;
        }
        read.names.push_back(name);
        if (overwrite)
        {
            read.overwrites.push_back(name);
        }
    }
    batch = read;
    return true;
}

std::string MakeCopySavedata(LocalStorage &storage, const XmbBatch &batch)
{
    FileStatus root;
    if (batch.action == XmbBatchAction::CopyToUser)
    {
        if (!storage.Status(usersDirectory + "/" + batch.destination, root))
        {
            return std::string();
        }
        const std::string savedata = SavedataDirectory(batch.destination);
        storage.MakeDirectory(savedata);
        return savedata;
    }
    const std::string device = kUsbDevice + batch.destination;
    if (batch.action != XmbBatchAction::CopyToUsb || !storage.Status(device, root))
    {
        return std::string();
    }
    // PS3/SAVEDATA, as the system makes it on a USB device it copies saves to.
    const std::string savedata = device + usbSavedataDirectory;
    storage.MakeDirectory(savedata.substr(0, savedata.rfind('/')));
    storage.MakeDirectory(savedata);
    return savedata;
}

Notice CopyXmbSaves(SaveBrowser &browser, const std::vector<std::string> &names,
                    const CopyPlace &place, BarDisplay &display, bool *copied)
{
    SetChanged(copied, false);
    display.OpenBar(kCopying);
    unsigned int shown = 0;
    bool any = false;
    for (std::size_t done = 0; done < names.size(); ++done)
    {
        if (StopAsked(display))
        {
            display.Close();
            return Result(std::string());
        }
        const std::string &name = names[done];
        // The XMB lists what the cloud had when the app last ran; a save gone since is an error.
        const Copied result = place.savedata.empty() || !browser.Has(name)
                                  ? Copied::Failed
                                  : browser.Copy(name, place);
        switch (result)
        {
        case Copied::Done:
            any = true;
            SetChanged(copied, true);
            break;
        case Copied::Exists:
            display.ShowBarError(Refusal(browser, name, kSameName));
            break;
        case Copied::NotAllowed:
            display.ShowBarError(Refusal(browser, name, kNotAllowed));
            break;
        case Copied::NoRoom:
            return EndWithError(display, kUsbFull);
        case Copied::Failed:
            return EndWithError(display, kCopyError);
        }
        FillBar(display, done + 1, names.size(), shown);
    }
    display.Close();
    // As the system ends a copy whose every save was refused: at the list, with nothing more said.
    return Result(any ? kCopied : std::string());
}

Notice UploadXmbSaves(SaveBrowser &browser, const std::vector<std::string> &names,
                      const std::vector<std::string> &overwrites, BarDisplay &display,
                      bool *uploaded)
{
    SetChanged(uploaded, false);
    display.OpenBar(kCopying);
    unsigned int shown = 0;
    bool any = false;
    for (std::size_t done = 0; done < names.size(); ++done)
    {
        if (StopAsked(display))
        {
            display.Close();
            return Result(std::string());
        }
        const std::string &name = names[done];
        if (RefusedOverCloudSave(browser, name, overwrites))
        {
            display.ShowBarError(Refusal(name, browser.LocalTitle(name), kSameName));
            FillBar(display, done + 1, names.size(), shown);
            continue;
        }
        switch (browser.Upload(name))
        {
        case Uploaded::Done:
            any = true;
            SetChanged(uploaded, true);
            break;
        case Uploaded::NotAllowed:
            display.ShowBarError(Refusal(name, browser.LocalTitle(name), kNotAllowed));
            break;
        case Uploaded::Failed:
            return EndWithError(display, kCopyError);
        }
        FillBar(display, done + 1, names.size(), shown);
    }
    display.Close();
    return Result(any ? kCopied : std::string());
}

Notice DeleteXmbSaves(SaveBrowser &browser, const std::vector<std::string> &names,
                      BarDisplay &display, bool *changed)
{
    SetChanged(changed, false);
    display.OpenBar(kDeleting);
    unsigned int shown = 0;
    // What is said of the saves the console has, which the system's words would leave out.
    std::string kept;
    for (std::size_t done = 0; done < names.size(); ++done)
    {
        // As the Saved Data Utility's cancel: no question, as a copy has; the save in hand is
        // deleted whole, and the delete ends with nothing more said.
        if (display.Cancelled())
        {
            display.Close();
            return Result(std::string());
        }
        const std::string &name = names[done];
        // The XMB lists what the cloud had when the app last ran; a save gone since is deleted
        // already, and the lists are to show it gone.
        if (!browser.Has(name))
        {
            SetChanged(changed, true);
        }
        // The browser keeps a save the console has too, gone from the cloud or not.
        switch (browser.Remove(name))
        {
        case RemoveResult::Removed:
            SetChanged(changed, true);
            break;
        case RemoveResult::OnConsole:
            kept += (kept.empty() ? "" : "\n") + ShownResult(name, RemoveResult::OnConsole).text;
            break;
        case RemoveResult::Failed:
            // As the Saved Data Utility's: the first error ends the delete where it is.
            return EndWithError(display, kDeleteError);
        }
        FillBar(display, done + 1, names.size(), shown);
    }
    display.Close();
    return kept.empty() ? Result(kDeleted, deletedNotice)
                        : Result(FitInDialog(std::string(), kept, std::string()));
}
