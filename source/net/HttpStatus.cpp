// SPDX-License-Identifier: GPL-3.0-or-later
#include "net/HttpStatus.h"

bool HttpSucceeded(long status)
{
    return status >= 200 && status < 300;
}
