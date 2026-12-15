#pragma once

/// Linked groups: copies of a group (groups.h) that all change when one is edited. ImGui editor only.
///
/// They have the same "_tb_linked_group_id"; "_tb_transformation" is where each one has been moved, turned or scaled to
/// (both keys are TrenchBroom's). Moving a closed group as a whole changes only its transformation; any other
/// change to its brushes, patches and entities is made in the others too, at the end of the same undo step.
/// The entities of each copy have names of their own, and target those in the same copy;
/// so it is with a "team" that nothing but the copies uses.
/// Groups in linked groups are not copied: linked copies can only be made of groups without any.

#include <cstddef>

namespace scene
{
class Node;
}

/// \brief Adds the commands.
void LinkedGroups_construct();

/// \brief The number of groups \p group is linked to, with itself; 1 if it is not.
std::size_t LinkedGroups_count( scene::Node& group );

/// \brief Called by groups.cpp around each undoable command.
void LinkedGroups_undoStart();
void LinkedGroups_undoFinish();

/// \brief Called before and after the transforms of all objects are applied.
void LinkedGroups_freezing();
void LinkedGroups_frozen();
