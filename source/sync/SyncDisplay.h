// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string>

/** The two progress bars the sync shows. */
enum class ProgressBar
{
    /** How far the current step is. */
    Overall,
    /** What is moving right now. */
    Current
};

/** How the user answered a question. */
enum class Answer
{
    Yes,
    No,
    /** The app is closing, so no answer came. */
    None
};

/** What the user sees of the sync, how the user stops it, and what the user decides. */
class SyncDisplay
{
  public:
    virtual ~SyncDisplay() = default;

    /** Sets the text above a bar. */
    virtual void SetText(ProgressBar bar, const std::string &text) = 0;
    /** Empties a bar. */
    virtual void Reset(ProgressBar bar) = 0;
    /** Fills a bar further by the given percentage points. */
    virtual void Advance(ProgressBar bar, unsigned int points) = 0;
    /** Whether the user has asked the sync to stop, or the app is closing. */
    virtual bool Cancelled() const = 0;
    /**
     * Asks a yes-or-no question in place of the progress bars, which come back with the next
     * change to them.
     * @param question the question, with what each answer does
     * @return the answer, once given
     */
    virtual Answer Ask(const std::string &question) = 0;
};

/** A display that shows nothing, for work whose progress someone else shows. */
class NoSyncDisplay : public SyncDisplay
{
  public:
    void SetText(ProgressBar, const std::string &) override {}
    void Reset(ProgressBar) override {}
    void Advance(ProgressBar, unsigned int) override {}
    /** Nothing shows a way to stop. */
    bool Cancelled() const override
    {
        return false;
    }
    /** Nothing shows the question, so no answer comes. */
    Answer Ask(const std::string &) override
    {
        return Answer::None;
    }
};

/**
 * What the user sees of a copy or a delete of several saves, as the Saved Data Utility shows one: a
 * message over one progress bar, which the back button asks to stop, and in its place a question
 * or an error.
 */
class BarDisplay
{
  public:
    virtual ~BarDisplay() = default;

    /** Shows a message over an empty bar; the user has not asked to stop yet. */
    virtual void OpenBar(const std::string &message) = 0;
    /**
     * Fills the bar further by the given percentage points; a question or an error that took its
     * place makes way for it first, the bar filled as it was.
     */
    virtual void AdvanceBar(unsigned int points) = 0;
    /** Whether the user has asked to stop, or the app is closing. */
    virtual bool Cancelled() const = 0;
    /** Takes back the user's ask to stop, and shows the bar again as it was. */
    virtual void Resume() = 0;
    /**
     * Asks in place of the bar whether to stop, with No focused, as the system asks it.
     * @return the answer, once given
     */
    virtual Answer AskToStop(const std::string &question) = 0;
    /**
     * Shows an error in place of the bar and waits until the user closes it, with the back button
     * only, as the Saved Data Utility's errors close.
     */
    virtual void ShowBarError(const std::string &message) = 0;
    /** Takes the bar away. */
    virtual void Close() = 0;
};
