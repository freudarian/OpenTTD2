/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file trees.h Models of trees, put together by rules. Uses no engine. */

#ifndef RIVERFOLD_ART_TREES_H
#define RIVERFOLD_ART_TREES_H

#include "parts.h"

namespace rf::art {

constexpr int TREE_SHAPES = 6; ///< Different models of each kind of tree.

/**
 * Tree of `Tree::size` 1, about 10 m high, with its foot on the ground. The trunk goes on below it for slopes.
 * @param kind As in `Tree::kind`.
 * @param shape Any number: the shapes repeat after TREE_SHAPES.
 * @param snow Snow lies on it.
 */
Model BuildTree(int kind, int shape, Detail detail, bool snow = false);

} // namespace rf::art

#endif /* RIVERFOLD_ART_TREES_H */
