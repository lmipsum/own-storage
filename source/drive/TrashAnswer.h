// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

/**
 * Whether Drive's answer to moving a file to the trash leaves the file out of the cloud: trashed,
 * or not found, as a file deleted for good since it was listed is. Only the trash's answer is read
 * so; to every other request a file not found is a failure.
 * @param status the trash request's HTTP status
 */
bool TrashLeftFileOut(long status);
