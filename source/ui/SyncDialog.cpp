// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/SyncDialog.h"

#include <sys/systime.h>
#include <sysutil/msg.h>

namespace
{
// The bars show a sync as well as an import, each of which a quit or a switch-off would leave half
// done.
const char kProgressText[] = "Own Storage\nDo not quit or switch off the PS3.";
const msgType kProgressType =
    static_cast<msgType>(MSG_DIALOG_MUTE_ON | MSG_DIALOG_DOUBLE_PROGRESSBAR);
// A copy or a delete of several saves shows one bar under its message, as the Saved Data
// Utility's does.
const msgType kBarType = static_cast<msgType>(MSG_DIALOG_MUTE_ON | MSG_DIALOG_SINGLE_PROGRESSBAR);
// Only Yes or No ends a question: closing it without an answer would leave the saves in doubt.
const msgType kQuestionType = static_cast<msgType>(MSG_DIALOG_NORMAL | MSG_DIALOG_BTN_TYPE_YESNO |
                                                   MSG_DIALOG_DISABLE_CANCEL_ON);
// The Saved Data Utility asks whether to stop a copy with No focused, so that a hasty X goes on.
const msgType kStopQuestionType =
    static_cast<msgType>(kQuestionType | MSG_DIALOG_DEFAULT_CURSOR_NO);
const msgType kErrorType = static_cast<msgType>(MSG_DIALOG_ERROR | MSG_DIALOG_BTN_TYPE_OK);
// The Saved Data Utility's errors in a copy or a delete have no OK: only the back button closes
// them. Their error code is left out, as the cloud's errors have none of the PS3's.
const msgType kBarErrorType = MSG_DIALOG_ERROR;
const msgType kInfoType = static_cast<msgType>(MSG_DIALOG_NORMAL | MSG_DIALOG_BTN_TYPE_OK);
// Without buttons: only the back button closes it, while the app waits for something else.
const msgType kWaitingType = MSG_DIALOG_NORMAL;
// No button has closed the question or message yet.
const int kNoButton = MSG_DIALOG_BTN_INVALID;
const unsigned int kPollMicroseconds = 100000;

/** The system's index of a progress bar. */
u32 Index(ProgressBar bar)
{
    return bar == ProgressBar::Overall ? MSG_PROGRESSBAR_INDEX0 : MSG_PROGRESSBAR_INDEX1;
}

/** Any button on the progress bars stops the sync; closing them from the app does not. */
void OnProgressButton(msgButton button, void *cancelled)
{
    if (button != MSG_DIALOG_BTN_NONE)
    {
        static_cast<std::atomic<bool> *>(cancelled)->store(true);
    }
}

/**
 * Keeps the button that closed a question or a message. A dialog the app closes reports no
 * button, and may report it only once the next one is open, which must not end that one's wait.
 */
void OnAnswerButton(msgButton button, void *pressed)
{
    if (button != MSG_DIALOG_BTN_NONE)
    {
        static_cast<std::atomic<int> *>(pressed)->store(button);
    }
}
} // namespace

SyncDialog::SyncDialog(const std::atomic<int> &quit, CancelHint &cancelHint)
    : m_quit(quit), m_cancelHint(cancelHint), m_cancelled(false), m_button(kNoButton),
      m_progressShown(false), m_progressType(kProgressType), m_progressMessage(kProgressText),
      m_barPoints{0, 0}
{
}

void SyncDialog::Open()
{
    OpenProgress(kProgressType, kProgressText);
}

void SyncDialog::OpenBar(const std::string &message)
{
    OpenProgress(kBarType, message);
}

void SyncDialog::OpenProgress(int type, const std::string &message)
{
    // Shown again, the dialog starts with empty bars, whatever the last task left in them.
    Close();
    m_progressType = type;
    m_progressMessage = message;
    m_barPoints[0] = 0;
    m_barPoints[1] = 0;
    m_cancelled = false;
    ShowProgress();
}

void SyncDialog::Close()
{
    // Taken back while the bar is still there, so that the next dialog does not get it.
    if (m_progressShown && ShowsOneBar())
    {
        m_cancelHint.Withdraw();
    }
    msgDialogAbort();
    m_progressShown = false;
}

bool SyncDialog::ShowsOneBar() const
{
    return m_progressType == kBarType;
}

void SyncDialog::ShowError(const std::string &message)
{
    ShowNotice(kErrorType, message);
}

void SyncDialog::ShowBarError(const std::string &message)
{
    ShowNotice(kBarErrorType, message);
}

void SyncDialog::ShowInfo(const std::string &message)
{
    ShowNotice(kInfoType, message);
}

bool SyncDialog::ShowWaiting(const std::string &message)
{
    Close();
    m_button = kNoButton;
    return OpenWhenFree(kWaitingType, message);
}

bool SyncDialog::WaitingClosed() const
{
    return m_button != kNoButton;
}

void SyncDialog::ShowNotice(int type, const std::string &message)
{
    Close();
    m_button = kNoButton;
    if (OpenWhenFree(type, message))
    {
        // Whichever of its buttons closes it.
        WaitForButton();
    }
}

void SyncDialog::SetText(ProgressBar bar, const std::string &text)
{
    ShowProgress();
    msgDialogProgressBarSetMsg(Index(bar), text.c_str());
}

void SyncDialog::Reset(ProgressBar bar)
{
    ShowProgress();
    m_barPoints[Index(bar)] = 0;
    msgDialogProgressBarReset(Index(bar));
}

void SyncDialog::Advance(ProgressBar bar, unsigned int points)
{
    ShowProgress();
    m_barPoints[Index(bar)] += points;
    msgDialogProgressBarInc(Index(bar), points);
}

void SyncDialog::AdvanceBar(unsigned int points)
{
    Advance(ProgressBar::Overall, points);
}

void SyncDialog::Resume()
{
    m_cancelled = false;
    ShowProgress();
}

bool SyncDialog::Cancelled() const
{
    return m_cancelled || m_quit != 0;
}

Answer SyncDialog::Ask(const std::string &question)
{
    return AskWith(kQuestionType, question);
}

Answer SyncDialog::AskToStop(const std::string &question)
{
    return AskWith(kStopQuestionType, question);
}

Answer SyncDialog::AskWith(int type, const std::string &question)
{
    Close();
    m_button = kNoButton;
    if (!OpenWhenFree(type, question))
    {
        return Answer::None;
    }
    switch (WaitForButton())
    {
    case MSG_DIALOG_BTN_YES:
        return Answer::Yes;
    case MSG_DIALOG_BTN_NO:
        return Answer::No;
    default:
        return Answer::None;
    }
}

void SyncDialog::ShowProgress()
{
    if (m_progressShown)
    {
        return;
    }
    while (msgDialogOpen2(static_cast<msgType>(m_progressType), m_progressMessage.c_str(),
                          OnProgressButton, &m_cancelled, nullptr) != 0)
    {
        if (m_quit != 0)
        {
            return;
        }
        sysUsleep(kPollMicroseconds);
    }
    m_progressShown = true;
    for (u32 index = MSG_PROGRESSBAR_INDEX0; index <= MSG_PROGRESSBAR_INDEX1; ++index)
    {
        if (m_barPoints[index] > 0)
        {
            msgDialogProgressBarInc(index, m_barPoints[index]);
        }
    }
    // Asked for on each showing: the system's dialog says "Back" again each time it opens.
    if (ShowsOneBar())
    {
        m_cancelHint.Ask();
    }
}

bool SyncDialog::OpenWhenFree(int type, const std::string &text)
{
    while (msgDialogOpen2(static_cast<msgType>(type), text.c_str(), OnAnswerButton, &m_button,
                          nullptr) != 0)
    {
        if (m_quit != 0)
        {
            return false;
        }
        sysUsleep(kPollMicroseconds);
    }
    return true;
}

int SyncDialog::WaitForButton()
{
    while (m_quit == 0)
    {
        const int button = m_button;
        if (button != kNoButton)
        {
            return button;
        }
        sysUsleep(kPollMicroseconds);
    }
    return MSG_DIALOG_BTN_NONE;
}
