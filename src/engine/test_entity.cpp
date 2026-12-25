#include "engine.hpp"

#if defined __PLATFORM_SUPPORTS_GOOGLETEST

#include <gtest/gtest.h>

// Dummy particle emitter class for test
class DummyEmitter {
public:
    bool triggered = false;
    void emit() { triggered = true; }
};

TEST(EntityTest, InstanceInstantiationDefault) {
    type::entity e;
    EXPECT_TRUE(e.empty());
    auto& inst = e.addInstance();
    EXPECT_FALSE(e.empty());
    EXPECT_EQ(e.size(), 1);
    EXPECT_TRUE(e.hasInstance(inst.id));
    EXPECT_EQ(inst.entity, &e);
}

TEST(EntityTest, InstanceInstantiationWithProperties) {
    type::entity e;
    properties props;
    props.set("test", 42);
    auto& inst = e.addInstance(props);
    EXPECT_TRUE(static_cast<properties&>(inst).has("test"));
    EXPECT_EQ(std::get<int>(static_cast<properties&>(inst).get("test")), 42);
    EXPECT_EQ(inst.entity, &e);
}

TEST(EntityTest, MultipleInstanceInstantiation) {
    type::entity e;
    int count = 5;
    properties props;
    auto& inst = e.addInstance(props, count);
    EXPECT_EQ(e.size(), count);
    for (auto& pair : e.getInstances()) {
        EXPECT_EQ(pair.second->entity, &e);
    }
}

TEST(EntityTest, TerminatorReleasesInstanceForReuse) {
    type::entity e;
    e.set("animated", true);
    auto& inst = e.addInstance();
    auto id = inst.id;

    // A terminating waypoint that finishes almost immediately (10 units at
    // speed 1000 => 0.01s duration), like the smoke/debris particles in the
    // explosion mechanics.
    spatial::position from(spatial::vector({ 0.0, 0.0, 0.0 }));
    spatial::position to(spatial::vector({ 10.0, 0.0, 0.0 }));
    inst.path.push_back(type::waypoint(from, to).terminate().speed(1000.0).go());

    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    e.animate();

    // The finished terminator must remove the instance from the live set so
    // it stops rendering and stops leaking (smoke used to accumulate forever).
    EXPECT_FALSE(e.hasInstance(id));
    EXPECT_EQ(e.size(), 0u);

    // The slot must be recycled by the next addInstance() instead of growing
    // the buffers with a brand-new instance.
    auto& reused = e.addInstance();
    EXPECT_EQ(e.size(), 1u);
    EXPECT_TRUE(e.hasInstance(reused.id));
    // A recycled slot starts from a clean state, not the previous occupant's
    EXPECT_DOUBLE_EQ(reused.position.alpha, 1.0);
}

TEST(EntityTest, ParticleEmitterManagement) {
    type::entity e;
    auto obj = std::make_shared<type::object>();
    e.setObject(obj);
    // The entity's object should be set and emitter assigned
    EXPECT_TRUE(e.object != nullptr);
    EXPECT_TRUE(obj->emitter == &e);
}

#endif
