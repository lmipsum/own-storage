// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "sync/SyncDisplay.h"
#include "ui/CancelHint.h"

#include <atomic>
#include <string>

/**
 * What the app tells and asks the user, in the system's message dialog: two progress bars, or one
 * for a copy, and in their place a question, a message or an error when one comes. The system
 * reports the buttons on the main thread, while it runs its callbacks, and the main thread closes
 * the dialog when the app ends; everything else is for the app thread.
 *
 * The system's dialog only ever calls the back button "Back"; the one bar of a copy or a delete
 * asks for the Saved Data Utility's "Cancel" each time it shows.
 */
class SyncDialog : public SyncDisplay, public BarDisplay
{
  public:
    /**
     * @param quit set when the app is closing, which ends any wait for the user
     * @param cancelHint who gives the one bar the back button's "Cancel"
     */
    SyncDialog(const std::atomic<int> &quit, CancelHint &cancelHint);
    SyncDialog(const SyncDialog &) = delete;
    SyncDialog &operator=(const SyncDialog &) = delete;

    /** Shows the progress bars for a new task, which the user has not stopped yet. */
    void Open();
    /** Takes the dialog away. */
    void Close() override;
    /** Shows an error in place of the progress bars and waits until the user closes it. */
    void ShowError(const std::string &message);
    /** Shows a message and waits until the user closes it. */
    void ShowInfo(const std::string &message);
    /**
     * Shows a message that stays while the app waits, until the user closes it with the back
     * button or Close() takes it away.
     * @return false when the app closes before it can be shown
     */
    bool ShowWaiting(const std::string &message);
    /** Whether the user has closed the message ShowWaiting() shows. */
    bool WaitingClosed() const;

    /** Brings the progress bars back first when a question or an error took their place. */
    void SetText(ProgressBar bar, const std::string &text) override;
    void Reset(ProgressBar bar) override;
    void Advance(ProgressBar bar, unsigned int points) override;
    bool Cancelled() const override;
    Answer Ask(const std::string &question) override;

    void OpenBar(const std::string &message) override;
    Answer AskToStop(const std::string &question) override;
    void ShowBarError(const std::string &message) override;
    void AdvanceBar(unsigned int points) override;
    void Resume() override;

  private:
    /**
     * Asks a yes-or-no question in place of the progress bars.
     * @param type the question's msgType, which says which answer is focused
     */
    Answer AskWith(int type, const std::string &question);
    /**
     * Shows a new task's progress dialog, with its bars empty; the user has not stopped it yet.
     * @param type the dialog's msgType, which says how many bars it has
     * @param message what it says above them
     */
    void OpenProgress(int type, const std::string &message);
    /** Shows the progress dialog, unless it is shown, with its bars filled as they were. */
    void ShowProgress();
    /**
     * Opens a dialog once the system lets it, which it does not while the last one is closing.
     * @param type the dialog's msgType
     * @param text what it says
     * @return false when the app closes first
     */
    bool OpenWhenFree(int type, const std::string &text);
    /**
     * Shows a message in place of what is shown and waits until the user closes it.
     * @param type the message's msgType, which says which buttons close it
     */
    void ShowNotice(int type, const std::string &message);
    /**
     * Waits until a button closes the question or error.
     * @return the button; MSG_DIALOG_BTN_NONE when the app closes first
     */
    int WaitForButton();

    /** Whether the progress dialog shown is a copy's or a delete's one bar. */
    bool ShowsOneBar() const;

    const std::atomic<int> &m_quit;
    CancelHint &m_cancelHint;
    /** Set when the user closes the progress bars, which stops the sync. */
    std::atomic<bool> m_cancelled;
    /** The button that closed the last question or message. */
    std::atomic<int> m_button;
    std::atomic<bool> m_progressShown;
    /** The progress dialog of the task: its msgType and message. */
    int m_progressType;
    std::string m_progressMessage;
    /** How full each bar is, as a dialog shown again starts empty. */
    unsigned int m_barPoints[2];
};
