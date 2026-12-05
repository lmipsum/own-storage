// SPDX-License-Identifier: GPL-3.0-or-later
#include "drive/TrashAnswer.h"

#include "net/HttpStatus.h"

bool TrashLeftFileOut(long status)
{
    return HttpSucceeded(status) || status == kHttpNotFound;
}
