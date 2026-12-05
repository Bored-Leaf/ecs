#include <limits>
#include <print>
#include <cassert>
#include <type_traits>

#include "details/entity.hpp"
#include "details/sparse_set.hpp"
#include "details/entity_manager.hpp"

#include "tests_include/user_type.hpp"

void bitManipulationTests();
void sparseSetTests();
void entityManagerTests();

struct Position {
    float x{};
    float y{};
    float z{};
};

int main() {
    bitManipulationTests();
    sparseSetTests();
    entityManagerTests();
    
    
    /*
        Tests overview
        Test components: 
            Postion
            Velocity
            User defined object. Have types that own data like std::string and std::vector. Count
                its copies and moves. Tests move semantics and lets Asan catch leaks and double frees.
                Destructor counter, destructor should only run once when removing component or entity.

        Test scene:
            Entity____|______Components
            e1        |      Position, Velocity, Custom
            e2        |      Position, Velocity 
            e3        |      Position, Custom
            e4        |      Velocity
            e5        |      None

        Tests cases
        1. kIndexBits and kGenerationBits: make a few entities and check
            that the index and generation come back unchanged, including the max index and generation.
        2. Add and get: Each added component can be read back with right values.
        3. View intersection:
              * Test scene not created
                View<Position, Velocity>    - expected gracefully returns nothing/empty iterator/empty range
              * Test scene created
                View<Position, Velocity>    - expected e1, e2
                View<Velocity, Position>    - expected e1, e2
                View<Position, Custom>      - expected e1, e3
                View<Velocity>              - expected e1, e2, e4
                View<Position, Velocity>    - expected nothing
            e5 never appears but is still alive.
        4. Swap remove (middle): Remove a components in the middle of the pool. The moved entity must still
            resolve its own data, the removed entity no longer has the component, the view result lose only
            that entity, and sparse and dense still agree.
        5. Swap remove (last): Needs no swap
        6. Move semantics: during swap remove the custom type is moved, not copied (check the counters), and
            ASan reports nothing.
        7. Generation, Handle Validity, and Destructor Lifecycle:
            - Add a Custom component to an entity.
            - Copy its handle (old_handle).
            - Destroy the entity. Assert that the Custom component's destructor runs exactly once here.
            - Assert that registry.has<Custom>(old_handle) is false and registry.is_alive(old_handle) is false.
            - Create a new entity (new_handle) that recycles the slot.
            - Assert old_handle and new_handle share the same index, but new_handle has a higher generation.
            - Assert old_handle is STILL not alive, and querying its components returns false/errors (stale handle check).
            - Assert new_handle IS alive, but does NOT inherit the old entity's Custom component.
            - Generation behavior: Ensure generation is never 0, and overflow/wrapping skips 0.
    */
}

void bitManipulationTests() {
    std::println("Bored Leaf's ECS Tests");

    std::println("-- Testing Bit manipulation's don't leak --");
    std::println("*Contains only static_asserts");
    static_assert(ecs::Entity::make(5, 1).generation() == 1);

    static_assert(ecs::Entity::make(ecs::Entity::kIndexMask, 1).index()  == ecs::Entity::kIndexMask);
    static_assert(ecs::Entity::make(ecs::Entity::kIndexMask, 1).generation() == 1);

    static_assert(ecs::Entity::make(0, ecs::Entity::kGenerationMask).index() == 0);
    static_assert(ecs::Entity::make(0, ecs::Entity::kGenerationMask).generation() == ecs::Entity::kGenerationMask);

    static_assert(ecs::Entity::make(ecs::Entity::kIndexMask, ecs::Entity::kGenerationMask).indexGeneration == 0xFFFF'FFFF);

    static_assert(ecs::Entity::fromHandle(ecs::Entity::make(5, 1).toHandle()) == ecs::Entity::make(5, 1));

    static_assert(ecs::Entity{}.isNull() == true);
    static_assert(ecs::Entity::make(0, 3).isNull() == false);
}

void sparseSetTests() {
    std::println("-- Testing SparseSet<T>::has() --");
    ecs::SparseSet<Position> sparseHasTest{};
    ecs::Entity entity{ecs::Entity::make(1, 1)};

    bool hasEmptySet{sparseHasTest.has(entity)};
    std::println("SparseSet<T>::has() with Empty set, should be false: {}", hasEmptySet);

    entity = ecs::Entity::make(50, 1);
    bool indexBeyondSize{sparseHasTest.has(entity)};
    std::println("SparseSet<T>::has() with entity index beyond sparse.size(), should be false: {}", indexBeyondSize);

    sparseHasTest.add(entity, Position(1.0, 1.0, 1.0));
    entity = ecs::Entity::make(25, 1);
    bool iskEmpty{sparseHasTest.has(entity)};
    std::println("SparseSet<T>::has() with index within sparse.size() but is kEmpty, should be false: {}", iskEmpty);

    entity = ecs::Entity::make(45, 2);
    sparseHasTest.add(entity, Position(2.0, 2.0, 2.0));
    bool hasComponent{sparseHasTest.has(entity)};
    std::println("SparseSet<T>::has() with entity with a component, should be true: {}", hasComponent);

    std::println("-- SparseSet<T>::add() - ABCD Test --");
    ecs::SparseSet<Position> sparseABCDTest{};
    ecs::Entity a{ecs::Entity::make(0, 1)};
    ecs::Entity b{ecs::Entity::make(1, 1)};
    ecs::Entity c{ecs::Entity::make(2, 1)};
    ecs::Entity d{ecs::Entity::make(3, 1)};
    Position aPosition{0.0, 0.0, 0.0};
    Position bPosition(1.0, 1.0, 1.0);
    sparseABCDTest.add(a, aPosition);
    sparseABCDTest.add(b, std::move(bPosition));
    sparseABCDTest.add(c, Position{2.0, 2.0, 2.0});
    sparseABCDTest.add(d, Position{3.0, 3.0, 3.0});
    sparseABCDTest.remove(b);
    sparseABCDTest.remove(d);
    bool aHas{sparseABCDTest.has(a)};
    bool bHas{sparseABCDTest.has(b)};
    bool cHas{sparseABCDTest.has(c)};
    bool dHas{sparseABCDTest.has(d)};
    std::println("Entity A should be true: {}", aHas);
    std::println("Entity B should be false: {}", bHas);
    std::println("Entity C should be true: {}", cHas);
    std::println("Entity D should be false: {}", dHas);
    std::println("Entity A Component Data, should be 0.0, 0.0, 0.0: {:.1f}, {:.1f}, {:.1f}", sparseABCDTest.get(a).x, sparseABCDTest.get(a).y, sparseABCDTest.get(a).z);
    std::println("Entity C Component Data, should be 2.0, 2.0, 2.0: {:.1f}, {:.1f}, {:.1f}", sparseABCDTest.get(c).x, sparseABCDTest.get(c).y, sparseABCDTest.get(c).z);

    // ================================== //

    std::println("-- SparseSet<T>::getdenseComponents - ABDC Test --");
    auto abdcViewEntities{sparseABCDTest.getDenseEntities()};
    auto abdcViewComponents{sparseABCDTest.getDenseComponents()};

    for (size_t i = 0; i < abdcViewEntities.size();i++) {
        std::print("{} : ", abdcViewEntities[i].index());
        std::println("{:.2f}, {:.2f}, {:.2f}", abdcViewComponents[i].x, abdcViewComponents[i].y,abdcViewComponents[i].z);
    }

    for (auto& element : abdcViewComponents) {
         element.x *= 2;
         element.y *= 2;
         element.z *= 2;
    }

    std::println("{} : {:.2f} {:.2f} {:.2f} ", a.index(), sparseABCDTest.get(a).x, sparseABCDTest.get(a).y, sparseABCDTest.get(a).z);
    std::println("{} : {:.2f} {:.2f} {:.2f} ", c.index(), sparseABCDTest.get(c).x, sparseABCDTest.get(c).y, sparseABCDTest.get(c).z);

    const ecs::SparseSet<Position> sparseABCDTestConst{sparseABCDTest};
    auto abdcViewComponentsConst{sparseABCDTestConst.getDenseComponents()};
    for (auto& element : abdcViewComponentsConst) {
        // Produces correct errors
        // element.x *= 2;
        // element.y *= 2;
        // element.z *= 2;
    }

    // ================================== //

    std::println("-- SparseSet<T>::get() - Testing const and non-const SparseSet<T> --");
    const ecs::SparseSet<Position>& sparseSetConstRef{sparseABCDTest};
    ecs::SparseSet<Position>&       sparseSetRef{sparseABCDTest};
    std::println("Entity A Component Data, should be 0.0, 0.0, 0.0: {:.1f}, {:.1f}, {:.1f}", sparseSetConstRef.get(a).x, sparseSetConstRef.get(a).y, sparseSetConstRef.get(a).z);
    std::println("Entity C Component Data, should be 2.0, 2.0, 2.0: {:.1f}, {:.1f}, {:.1f}", sparseSetConstRef.get(c).x, sparseSetConstRef.get(c).y, sparseSetConstRef.get(c).z);
    // The result of sparseSetConstRef.get() is a const.
    static_assert(std::is_const_v<std::remove_reference_t<decltype(sparseSetConstRef.get(a))>>, "SparseSet<T>::get() does not return a const reference for a const sparseSet<T>!");
    // The result of sparseSetConstRef.get() is not const.
    static_assert(!std::is_const_v<std::remove_reference_t<decltype(sparseSetRef.get(a))>>, "SparseSet<T>::get() does not return a non-const refernce for a non-const sparseSet<T>!");
    sparseSetRef.get(a).x = 5.0;
    std::println("Entity A component.x Data, should be 5.0: {:.1f}", sparseSetRef.get(a).x);

    // ================================== //

    std::println("-- SparseSet<T>::getDenseComponents - Testing const and non-const SparseSet<T> --");
    static_assert(std::is_const_v<std::remove_reference_t<decltype(sparseSetConstRef.getDenseComponents())::element_type>>);
    static_assert(!std::is_const_v<std::remove_reference_t<decltype(sparseSetRef.getDenseComponents())>>);
    static_assert(std::is_const_v<std::remove_reference_t<decltype(sparseSetConstRef.getDenseEntities())::element_type>>);

    // ================================== //

    std::println("-- SparseSet<T>::add() - Testing forward referencing --");
    UserType namedVariableAdd{"Named"};
    ecs::Entity forwardRefTestEntity1{ecs::Entity::make(0, 1)};
    ecs::SparseSet<UserType> sparseSetForwardAdd1{};
    sparseSetForwardAdd1.add(forwardRefTestEntity1, namedVariableAdd);
    std::println("SparseSet<T>::add() Named variable, expected 1 copies: {}, and 0 moves: {}", UserType::getConstructorCopies(), UserType::getConstructorMoves());
    UserType::resetConstructorCopies();
    UserType::resetConstructorMoves();

    ecs::Entity forwardRefTestEntity2{ecs::Entity::make(1, 1)};
    ecs::SparseSet<UserType> sparseSetForwardAdd2{};
    sparseSetForwardAdd2.add(forwardRefTestEntity2, UserType{"Temporary"});
    std::println("SparseSet<T>::add() Temporary variable, expected 0 copies: {}, and 1 move: {}", UserType::getConstructorCopies(), UserType::getConstructorMoves());
    UserType::resetConstructorCopies();
    UserType::resetConstructorMoves();

    ecs::Entity forwardRefTestEntity3{ecs::Entity::make(2, 1)};
    UserType movedVariableAdd{"Moved"};
    ecs::SparseSet<UserType> sparseSetForwardAdd3{};
    sparseSetForwardAdd3.add(forwardRefTestEntity3, std::move(movedVariableAdd));
    std::println("SparseSet<T>::add() std::moved named variable, expected 0 copies: {}, and 1 move: {}", UserType::getConstructorCopies(), UserType::getConstructorMoves());
    UserType::resetConstructorCopies();
    UserType::resetConstructorMoves();

    // ================================== //

    std::println("-- SparseSet<T>::replace() - Testing forward Referencing --");
    UserType replaceInitComponent{"Init"};
    ecs::Entity forwardRefReplaceDummyEntity{ecs::Entity::make(0, 1)};
    ecs::SparseSet<UserType> sparseSetForwardReplace{};
    sparseSetForwardReplace.add(forwardRefReplaceDummyEntity, replaceInitComponent);
    std::println("SparseSet<T>::replace init component is {}", sparseSetForwardReplace.get(forwardRefReplaceDummyEntity).m_str);
    UserType::resetAllCopyMoves();

    UserType replaceMoved{"Named"};
    sparseSetForwardReplace.replace(forwardRefReplaceDummyEntity, replaceMoved);
    std::println("SparseSet<T>::replace named variable, expected be \"Named\": {}", sparseSetForwardReplace.get(forwardRefReplaceDummyEntity).m_str);
    std::println("SparseSet<T>::replace named variable, expected 0 copy constructors: {}, and 0 move constructors: {}", UserType::getConstructorCopies(), UserType::getConstructorMoves());
    std::println("SparseSet<T>::replace named variable, expected 1 copy assignments: {}, and 0 move assignments: {}", UserType::getAssignmentCopies(), UserType::getAssignmentMoves());
    UserType::resetAllCopyMoves();

    sparseSetForwardReplace.replace(forwardRefReplaceDummyEntity, UserType{"Temporary"});
    std::println("SparseSet<T>::replace temporary variable, expected be \"Temporary\": {}", sparseSetForwardReplace.get(forwardRefReplaceDummyEntity).m_str);
    std::println("SparseSet<T>::replace temporary variable, expected 0 copy constructors: {}, and 0 move constructors: {}", UserType::getConstructorCopies(), UserType::getConstructorMoves());
    std::println("SparseSet<T>::replace temporary variable, expected 0 copy assignments: {}, and 1 move assignments: {}", UserType::getAssignmentCopies(), UserType::getAssignmentMoves());
    UserType::resetAllCopyMoves();

    UserType movedVariableReplace{"Moved"};
    sparseSetForwardReplace.replace(forwardRefReplaceDummyEntity, std::move(movedVariableReplace));
    std::println("SparseSet<T>::replace moved variable, expected be \"Moved\": {}", sparseSetForwardReplace.get(forwardRefReplaceDummyEntity).m_str);
    std::println("SparseSet<T>::replace moved variable, expected 0 copy constructors: {}, and 0 move constructors: {}", UserType::getConstructorCopies(), UserType::getConstructorMoves());
    std::println("SparseSet<T>::replace moved variable, expected 0 copy assignments: {}, and 1 move assignments: {}", UserType::getAssignmentCopies(), UserType::getAssignmentMoves());
    UserType::resetAllCopyMoves();

    // ================================== //

    std::println("-- SparseSet<T>::addOrReplace() - Testing forward referencing --");
    UserType addOrReplaceComponent1{"Add"};
    ecs::Entity addOrReplaceEntity{ecs::Entity::make(0, 1)};
    ecs::SparseSet<UserType> sparseSetForwardAddOrReplace{};
    sparseSetForwardAddOrReplace.addOrReplace(addOrReplaceEntity, addOrReplaceComponent1);
    std::println("SparseSet<T>::addOrReplace entity has no component, expected to be \"Add\": {}", sparseSetForwardAddOrReplace.get(addOrReplaceEntity).m_str);
    std::println("SparseSet<T>::addOrReplace entity has no component, expected 1 copy constructors: {}, and 0 move constructors: {}", UserType::getConstructorCopies(), UserType::getConstructorMoves());
    std::println("SparseSet<T>::addOrReplace entity has no component, expected 0 copy assignments: {}, and 0 move assignments: {}", UserType::getAssignmentCopies(), UserType::getAssignmentMoves());
    UserType::resetAllCopyMoves();

    UserType addOrReplaceComponent2{"Replace"};
    sparseSetForwardAddOrReplace.addOrReplace(addOrReplaceEntity, addOrReplaceComponent2);
    std::println("SparseSet<T>::addOrReplace entity has a component, expected to be \"Replace\": {}", sparseSetForwardAddOrReplace.get(addOrReplaceEntity).m_str);
    std::println("SparseSet<T>::addOrReplace entity has a component, expected 0 copy constructors: {}, and 0 move constructors: {}", UserType::getConstructorCopies(), UserType::getConstructorMoves());
    std::println("SparseSet<T>::addOrReplace entity has a component, expected 1 copy assignments: {}, and 0 move assignments: {}", UserType::getAssignmentCopies(), UserType::getAssignmentMoves());
    UserType::resetAllCopyMoves();
}

void entityManagerTests() {
    std::println("-- EntityManager - Fresh State --");
    ecs::EntityManager entityManagerFreshStart1{};
    ecs::Entity freshStartEntity1{entityManagerFreshStart1.create()};
    ecs::Entity freshStartEntity2{entityManagerFreshStart1.create()};
    std::println("EntityManager::create first entity index and generation, expected index 0: {}, and generation 1: {}", freshStartEntity1.index(), freshStartEntity1.generation());
    std::println("EntityManager::create second entity index and generation, expected index 1: {}, and generation 1: {}", freshStartEntity2.index(), freshStartEntity2.generation());
    std::println("EntityManager::isAlive first entity alive, expected true: {}", entityManagerFreshStart1.isAlive(freshStartEntity1));
    std::println("EntityManager::isAlive second entity alive, expected true: {}", entityManagerFreshStart1.isAlive(freshStartEntity2));

    ecs::EntityManager entityManagerFreshStart2{};
    constexpr auto maxEntities{std::numeric_limits<uint16_t>::max()};
    bool indicesIncrementBy1{true};
    bool allGenerationEqual1{true};
    bool allEntitiesAlive{true};
    for (size_t i = 0; i < maxEntities; i++) {
        ecs::Entity e{entityManagerFreshStart2.create()};
        if (e.index() != i) indicesIncrementBy1 = false;
        if (e.generation() != 1) allGenerationEqual1 = false;
        if (entityManagerFreshStart2.isAlive(e) == false) allEntitiesAlive = false;
    }
    std::println("EntityManager::create (create n Entities) entity index all incremement by 1, expected true: {}", indicesIncrementBy1);
    std::println("EntityManager::create (create n Entities) entity generation all 1, expected true: {}", allGenerationEqual1);
    std::println("EntityManager::create (create n Entities) all entities alive, expected true: {}", allEntitiesAlive);
    
    // ================================== //

    std::println("-- EntityManager - Destroy and staleness --");
    ecs::EntityManager entityManagerDestoryAndStaleness{};
    ecs::Entity destroyAndStalenessEntity1{entityManagerDestoryAndStaleness.create()};
    ecs::Entity destroyAndStalenessEntity2{entityManagerDestoryAndStaleness.create()};
    ecs::Entity destroyAndStalenessEntity3{entityManagerDestoryAndStaleness.create()};
    entityManagerDestoryAndStaleness.destroy(destroyAndStalenessEntity2);
    std::println("EntityManager::destroy entity handles dead and alive, expected true: {}", entityManagerDestoryAndStaleness.isAlive(destroyAndStalenessEntity1));
    std::println("EntityManager::destroy entity handles dead and alive, expected false: {}", entityManagerDestoryAndStaleness.isAlive(destroyAndStalenessEntity2));
    std::println("EntityManager::destroy entity handles dead and alive, expected true: {}", entityManagerDestoryAndStaleness.isAlive(destroyAndStalenessEntity3));

    ecs::Entity destroyAndStalenessEntity4{entityManagerDestoryAndStaleness.create()};
    std::println("EntityManager::create entity takes previous destroyed entity position, expected index 1: {}, and generation 2: {}", destroyAndStalenessEntity4.index(), destroyAndStalenessEntity4.generation());
    
    // ================================== //

    std::println("-- EntityManager - Free List --");
    ecs::EntityManager entityManagerFreeList{};
    ecs::Entity freeListA{entityManagerFreeList.create()};
    ecs::Entity freeListB{entityManagerFreeList.create()};
    ecs::Entity freeListC{entityManagerFreeList.create()};
    entityManagerFreeList.destroy(freeListA);
    entityManagerFreeList.destroy(freeListB);
    entityManagerFreeList.destroy(freeListC);
    ecs::Entity freeListAA{entityManagerFreeList.create()};
    ecs::Entity freeListBB{entityManagerFreeList.create()};
    ecs::Entity freeListCC{entityManagerFreeList.create()};
    std::println("EntityManager::create (FreeList) entity come back in right order, expected index 2: {}, and generation 2: {}", freeListAA.index(), freeListAA.generation());
    std::println("EntityManager::create (FreeList) entity come back in right order, expected index 1: {}, and generation 2: {}", freeListBB.index(), freeListBB.generation());
    std::println("EntityManager::create (FreeList) entity come back in right order, expected index 0: {}, and generation 2: {}", freeListCC.index(), freeListCC.generation());
    ecs::Entity freeListD{entityManagerFreeList.create()};
    std::println("EntityManager::create (FreeList) no free slots left so new slot, expected index 3: {}, and generation 1: {}", freeListD.index(), freeListD.generation());

    entityManagerFreeList.destroy(freeListD);
    ecs::Entity freeListDD{entityManagerFreeList.create()};
    entityManagerFreeList.destroy(freeListDD);
    ecs::Entity freeListDDD{entityManagerFreeList.create()};
    std::println("EntityManager::create (FreeList) interleave destroy and create resusing the same slot, expected index 3: {}, and generation 3: {}", freeListDDD.index(), freeListDDD.generation());

    entityManagerFreeList.destroy(freeListDDD);
    ecs::Entity freeListDDDD{entityManagerFreeList.create()};
    ecs::Entity freeListE{entityManagerFreeList.create()};
    std::println("EntityManager::create (FreeList) head was kEmpty created two times, expected index 4: {}, and generation 1: {}", freeListE.index(), freeListE.generation());

    std::println("-- EntityManager::isAlive invalid handles --");
    ecs::EntityManager entityManagerEmpty{};
    ecs::Entity defaultEntity{};
    std::println("EntityManager::isAlive on a default constructed entity in empty entity manager, expected false: {}", entityManagerEmpty.isAlive(defaultEntity));
    std::println("EntityManager::isAlive on a default constructed entity in non-empty entity manager, expected false: {}", entityManagerFreeList.isAlive(defaultEntity));
    ecs::EntityManager entityManagerFull{entityManagerFreshStart2};
    ecs::Entity invalidEntity{ecs::Entity::make(maxEntities, 1)};
    ecs::Entity validEntity{ecs::Entity::make(maxEntities - 1, 1)};
    std::println("EntityManager::isAlive on entity with entityManager.slots.size() index, expected false: {}", entityManagerFull.isAlive(invalidEntity));
    std::println("EntityManager::isAlive on entity with entityManager.slots.size() - 1 index, expected true: {}", entityManagerFull.isAlive(validEntity));

    ecs::EntityManager entityManagerOutofRange{};
    entityManagerOutofRange.create();
    entityManagerOutofRange.create();
    entityManagerOutofRange.create();
    ecs::Entity outOfRangeEntity{ecs::Entity::make(10, 1)};
    std::println("EntityManager::isAlive on entity with out-of-range index, expected false: {}", entityManagerOutofRange.isAlive(outOfRangeEntity));

    ecs::Entity falseGenerationEntity{ecs::Entity::make(5, 2)};
    std::println("EntityManager::isAlive on entity with in-range index but false generation, expected false: {}", entityManagerFull.isAlive(falseGenerationEntity));

    std::println("-- EntityManager Generation Wrap --");
    ecs::EntityManager entityManagerGenWrap{};
    ecs::Entity originalOneGenEntity{entityManagerGenWrap.create()};
        entityManagerGenWrap.destroy(originalOneGenEntity);
    for (size_t i = 0; i < maxEntities - 2; i++) {
        ecs::Entity e{entityManagerGenWrap.create()};
        entityManagerGenWrap.destroy(e);
    }
    ecs::Entity maxGenEntity{entityManagerGenWrap.create()};
    std::println("EntityManager entity max generation, expected {}: {}", maxEntities, maxGenEntity.generation());
    entityManagerGenWrap.destroy(maxGenEntity);
    ecs::Entity oneGenEntity{entityManagerGenWrap.create()};
    std::println("EntityManager entity max generation, expected 1: {}", oneGenEntity.generation());
    std::println("EntityManager generation wrapped entity is valid, expected true: {}", entityManagerGenWrap.isAlive(oneGenEntity));
    std::println("EntityManager original generation-1 entity is valid (the accepted ABA Behaviour), expected true: {}", entityManagerGenWrap.isAlive(originalOneGenEntity));

    std::println("-- EntityManager - Aborts --");
    // TODO: Use Google tests for the death tests. For now just test one at a time and comment out when aborts.
    ecs::EntityManager entityManagerAborts{};
    ecs::Entity abortfirstEntity{entityManagerAborts.create()};
    //entityManagerAborts.destroy(ecs::Entity());   // Null Generation message abort successful

    ecs::Entity abortSecondEntity{entityManagerAborts.create()};
    ecs::Entity abortSecondEntityCopy{ecs::Entity::make(abortSecondEntity.index() + 1, abortSecondEntity.generation())};
    // entityManagerAborts.destroy(abortSecondEntityCopy);  // Entity with index larger than current size message abort successful

    entityManagerAborts.destroy(abortfirstEntity);
    // entityManagerAborts.destroy(abortfirstEntity);  // Stale generation on destroy on same handle twice message abort successful
    
    ecs::Entity abortThirdEntity{entityManagerAborts.create()};
    ecs::Entity abortThirdEntityCopy{ecs::Entity::make(abortThirdEntity.index(), abortThirdEntity.generation() + 1)};
    // entityManagerAborts.destroy(abortThirdEntityCopy);  // Stale generation on destroy on entity with future generation message abort successful

    ecs::EntityManager entityManagerAborts2{};
    for (size_t i = 0; i < maxEntities; i++) {
        ecs::Entity e{entityManagerAborts2.create()};    
    }
    // entityManagerAborts2.create();   // Max entity count on create message abort successful
}