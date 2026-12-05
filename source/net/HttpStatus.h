// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

/** An HTTP answer's status that names a resource the server no longer has. */
constexpr long kHttpNotFound = 404;

/** Whether an HTTP status says the request succeeded: a 2xx one. */
bool HttpSucceeded(long status);
