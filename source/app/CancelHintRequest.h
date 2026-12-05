// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "sync/LocalStorage.h"
#include "ui/CancelHint.h"

#include <string>

/**
 * Asks the launcher plugin for the bar's "Cancel": only the VSH can set the hint's word, which the
 * plugin does while the request file is there and the system's message dialog is open
 * (plugin/launcher/source/cancel_hint.c). Without the plugin nothing takes the file, and the hint
 * stays "Back".
 */
class CancelHintRequest : public CancelHint
{
  public:
    /**
     * @param storage the console's hard disk
     * @param requestFile the file the launcher plugin takes the ask from
     */
    CancelHintRequest(LocalStorage &storage, const std::string &requestFile);

    void Ask() override;
    void Withdraw() override;

  private:
    LocalStorage &m_storage;
    const std::string m_requestFile;
};
