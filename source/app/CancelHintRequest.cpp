// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/CancelHintRequest.h"

#include "app/DebugLog.h"

CancelHintRequest::CancelHintRequest(LocalStorage &storage, const std::string &requestFile)
    : m_storage(storage), m_requestFile(requestFile)
{
}

void CancelHintRequest::Ask()
{
    if (!m_storage.Write(m_requestFile, std::string()))
    {
        debugPrintf("CancelHintRequest::Ask: %s cannot be written\n", m_requestFile.c_str());
    }
}

void CancelHintRequest::Withdraw()
{
    m_storage.Remove(m_requestFile);
}
