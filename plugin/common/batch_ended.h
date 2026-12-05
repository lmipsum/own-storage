// SPDX-License-Identifier: GPL-3.0-or-later
// The ended flows the launcher still has to free, a file each in OWNS_TMP_DIRECTORY named after
// the flow's address and holding it (heap_address.h). A flow ends from paf's job, or from the
// launcher's recovery, while paf's job and explore_plugin may still have a callback of the flow's
// queued; it is freed only on a launcher round after the one that first saw its file, so at least
// one whole round (some 0.3 s) after it ended. A file is written under a name of its own and only
// then renamed, so a round never reads one half written.

#ifndef OWNS_BATCH_ENDED_H
#define OWNS_BATCH_ENDED_H

#include <stddef.h>

// The stems after OWNS_TMP_DIRECTORY "/": being written, ended, seen by a round.
#define BATCH_ENDED_WRITING_STEM "owns_batch_writing_"
#define BATCH_ENDED_STEM "owns_batch_ended_"
#define BATCH_ENDED_SEEN_STEM "owns_batch_seen_"
// The longest such file's path.
#define BATCH_ENDED_PATH_BYTES 64

/** Frees an ended object the files named. */
typedef void (*batch_ended_free)(void *object);

/**
 * An ended object's file path: the directory, a stem and the object's address in hex.
 * @return the path's length; 0 when it does not fit
 */
size_t batch_ended_path(const char *stem, const void *object, char *path, size_t room);

/**
 * Hands an object over to be freed on a later round (batch_ended_round).
 * @return 1 when its file is there under the ended name
 */
int batch_ended_hand_over(const void *object);

/**
 * One launcher round: frees each object whose file an earlier round saw, then marks the files
 * that ended since as seen. A file that does not read back as written is taken away only once an
 * earlier round saw it so, so that no round takes one being written.
 * @param size the objects' size, which their addresses must have room for on the VSH's heap
 */
void batch_ended_round(size_t size, batch_ended_free free_object);

/** As the console starts: takes every such file away; the objects are gone with the VSH's heap. */
void batch_ended_forget(void);

#endif
