// SPDX-License-Identifier: GPL-3.0-or-later
// A walk of a paf widget tree, for the widgets of a class that no name finds.

#ifndef OWNS_WIDGET_TREE_H
#define OWNS_WIDGET_TREE_H

/** Whether a widget is of a paf class or derives from it, by its virtual IsInherit. */
int widget_is(void *widget, const char *type);

/** How many children a widget has. */
int widget_child_count(const void *widget);

/**
 * The widgets of a class in a tree, depth first, within the walk's limits; a match's own children
 * are not searched.
 * @param type the class name its WidgetType returns
 * @param found receives them
 * @param room found's places
 * @return how many were stored in found
 */
int widget_tree_find(void *root, const char *type, void **found, int room);

#endif
