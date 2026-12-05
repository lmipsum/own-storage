// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

/**
 * Whoever can make the back button's hint on a copy's or a delete's bar read the system's
 * "Cancel", as the Saved Data Utility's does: the system's message dialog itself only ever says
 * "Back".
 */
class CancelHint
{
  public:
    virtual ~CancelHint() = default;

    /** Asks for "Cancel" on the bar that has just opened. */
    virtual void Ask() = 0;
    /** Takes the ask back before the bar goes, so that no other dialog gets it. */
    virtual void Withdraw() = 0;
};
