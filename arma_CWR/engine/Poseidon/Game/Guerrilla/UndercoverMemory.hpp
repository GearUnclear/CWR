#pragma once

// Per-group compromise memory that outlives the sensor record.
//
// A Target is disposable sensory data: TargetList::Manage deletes it as soon
// as the tracked entity is out of range of every group member.  The undercover
// verdict on that record (Target::ucCompromised) is not disposable - by
// default a group remembers a face for good.  So AIGroup moves the verdict in
// here when a compromised record is evicted (Remember) and moves it back when
// the entity gets a fresh record (Recall).  The rows live and die with the
// group and are saved inside it.
//
// Only entities out of range have a row: the undercover queries (witness
// counts, status) keep reading live Target records alone.

#include <Poseidon/Foundation/Containers/Array.hpp>
#include <Poseidon/Foundation/Time/Time.hpp>
#include <Poseidon/Foundation/Types/LLinks.hpp>
#include <Poseidon/IO/Serialization/SerializeClass.hpp>

class ParamArchive;

namespace Poseidon
{
class EntityAI;
struct Target;

namespace Guerrilla
{

class UndercoverMemory
{
  public:
    // keep the verdict of a record about to be deleted; a record that is not
    // compromised, or whose entity is gone or destroyed, leaves no row
    void Remember(const Target& target);
    // put a remembered verdict back on a fresh record of the same entity and
    // drop the row.  The compromise time is the original one, so the optional
    // undercoverForgetSeconds decay keeps running while out of range.
    void Recall(Target& target);
    void Clear() { _rows.Clear(); }
    int Size() const { return _rows.Size(); }

    // writes into the owning group's own scope; no entry at all when empty
    LSError Serialize(ParamArchive& ar);

  private:
    struct Row
    {
        LLink<EntityAI> entity; // a deleted entity reads back as null
        Foundation::Time compromisedTime = TIME_MIN;

        LSError Serialize(ParamArchive& ar);
    };

    void DropDeadRows();

    AutoArray<Row> _rows;
};

} // namespace Guerrilla
} // namespace Poseidon
