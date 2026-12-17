#pragma once

/// Groups: objects that are selected, moved and copied as one. ImGui editor only (Groups_construct).
///
/// A group is a func_group entity with the keys "_tb_type" "_tb_group", "_tb_id" and "_tb_name" (those of TrenchBroom);
/// its brushes and patches are the group's. Entities and groups in it have the key "_tb_group" with its id.
/// Other func_groups are no groups.
/// A closed group is selected as a whole. One group can be open: only what is in it can be selected then.

#include "scenelib.h"
#include "math/vectorfwd.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

class Selectable;

/// \brief The groups of the map, for one pass over it: do not keep it.
class GroupIndex
{
	std::map<std::string, scene::Node*> m_groups; ///< by id
	scene::Node* m_open = nullptr;

	const scene::Node* m_lastEntity = nullptr;
	scene::Node* m_lastClosed = nullptr;
	bool m_lastLocked = false;
	void find( scene::Node& entity );

	class Whole;
	std::map<scene::Node*, std::unique_ptr<Whole>> m_wholes;
	std::map<scene::Node*, std::vector<Selectable*>> m_members;
	bool m_membersGathered = false;
	void gatherMembers();
public:
	GroupIndex();
	~GroupIndex();
	GroupIndex( const GroupIndex& ) = delete;
	GroupIndex& operator=( const GroupIndex& ) = delete;

	bool empty() const {
		return m_groups.empty();
	}
	scene::Node* byId( const char* id ) const;
	int unusedId() const;
	/// \brief The group \p entity is directly in, or that it is itself; null if none.
	scene::Node* group( scene::Node& entity ) const;
	/// \brief The outermost closed group that has \p entity in it or is it; null if it can be selected on its own.
	scene::Node* closed( scene::Node& entity ){
		find( entity );
		return m_lastClosed;
	}
	/// \brief True if a group is open and \p entity is neither it nor in it.
	bool locked( scene::Node& entity ){
		find( entity );
		return m_lastLocked;
	}
	bool locked( const scene::Path& path ){
		return m_open != nullptr && path.size() > 1 && locked( path[1].get() );
	}
	/// \brief What a click on the object at \p path selects: \p selectable or the whole closed group around it.
	Selectable& selectable( const scene::Path& path, Selectable& selectable );
	/// \brief The group that \p selectable stands for; null if it is an object.
	scene::Node* groupOf( const Selectable* selectable ) const;
	/// \brief Everything in the closed group \p group.
	const std::vector<Selectable*>& members( scene::Node& group );
};

/// \brief Switches groups on and adds their commands, except those that ask for a name.
void Groups_construct();

bool Node_isGroup( scene::Node& node );
const char* Group_getName( scene::Node& group );
/// \brief The open group; null if none.
scene::Node* Groups_getOpen();
void Groups_open( scene::Node& group );
/// \brief Closes the open group and opens the one around it, if any; false if none was open.
bool Groups_close();
/// \brief The closed groups in the selection.
std::vector<scene::Node*> Groups_selected();

/// \brief Adds a closed group with all that is in it to the selection.
void Groups_select( scene::Node& group );

/// \brief True if something is selected that can become a group.
bool Groups_canCreate();
/// \brief Adds an empty group to the map, inside an undoable command that fills it.
scene::Node& Groups_insert( const char* name );
void Groups_create( const char* name );
/// \brief Renames the selected groups or, if none is selected, the open one.
void Groups_rename( const char* name );

/// \brief True if \p node, an entity, has nothing in it and can be deleted with its last brush: entities can still be in a group.
bool Node_isEmptied( scene::Node& node );

/// \brief New ids for copies of groups, and for what is in them.
void Groups_cloned( const std::vector<scene::Node*>& entities );
/// \brief Prepares the map under \p root to be merged into the open one.
void Groups_importing( scene::Node& root );

/// \brief Called by the undo system and the scene graph: new objects go to the open group, empty groups are deleted.
void Groups_undoStart();
void Groups_undoFinish();
/// \brief Called after undo and redo: objects that were put back are not selected, the rest of their group can be.
void Groups_undone();
/// \brief Selects the whole of each closed group that is selected in part.
void Groups_completeSelection();
void Groups_inserted( scene::Instance& instance );

/// \brief Covers what has been drawn with \p colour, see-through.
void Groups_drawDim( const Vector3& colour );
