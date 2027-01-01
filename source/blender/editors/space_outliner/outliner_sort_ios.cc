/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup spoutliner
 *
 * iPad: objects and collections are reordered by dragging, without looking for a sorting setting.
 * A list sorted another way keeps its sorting until a row is dropped somewhere new. Then the order
 * on screen is kept, the move is made in it, and the list becomes "Custom".
 */

#include "BLI_build_config.hh"

#if OS_IOS

#  include "BLI_listbase.hh"

#  include "DNA_collection_types.h"
#  include "DNA_object_types.h"
#  include "DNA_space_types.h"

#  include "BKE_collection.hh"

#  include "outliner_intern.hh"
#  include "tree/tree_display.hh"

namespace blender::ed::outliner {

bool outliner_reorder_allowed_ios(const SpaceOutliner *space_outliner)
{
  return space_outliner->outlinevis == SO_VIEW_LAYER;
}

/** Write the order of the rows below `parent` into the sort indices. */
static void record_order(Main *bmain,
                         Scene *scene,
                         ListBaseT<TreeElement> *rows,
                         const TreeElement *parent)
{
  Collection *collection = nullptr;
  bool parented = false;
  for (const TreeElement *te = parent; te != nullptr && collection == nullptr; te = te->parent) {
    parented = parented || te->idcode == ID_OB;
    if (outliner_is_collection_tree_element(te)) {
      collection = outliner_collection_from_tree_element(te);
    }
  }

  int index = 0;
  for (TreeElement &te : *rows) {
    const TreeStoreElem *tselem = TREESTORE(&te);
    if (collection && tselem->type == TSE_SOME_ID && te.idcode == ID_OB) {
      Object *object = id_cast<Object *>(tselem->id);
      CollectionObject *cob = BKE_collection_object_find_in(*collection, *object);
      if (cob == nullptr) {
        /* A child object that lives in another collection than its parent. */
        if (Collection *other = BKE_collection_object_find(bmain, scene, nullptr, object)) {
          cob = BKE_collection_object_find_in(*other, *object);
        }
      }
      if (cob) {
        (parented ? cob->parented_sort_index : cob->sort_index) = index++;
      }
    }
    else if (collection && outliner_is_collection_tree_element(&te)) {
      Collection *child = outliner_collection_from_tree_element(&te);
      if (CollectionChild *link = child ? BKE_collection_child_find(collection, child) : nullptr) {
        link->sort_index = index++;
      }
    }
    record_order(bmain, scene, &te.subtree, &te);
  }
}

void outliner_sort_record_ios(Main *bmain, Scene *scene, SpaceOutliner *space_outliner)
{
  record_order(bmain, scene, &space_outliner->runtime->tree, nullptr);
  space_outliner->sort_method = SO_SORT_CUSTOM;
}

}  // namespace blender::ed::outliner

#endif /* OS_IOS */
