#pragma once

#include <Jolt/Jolt.h>
#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Physics/PhysicsSettings.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/CastResult.h>

#include <thread>

namespace Layers {
    static constexpr JPH::ObjectLayer NON_MOVING = 0;
    static constexpr JPH::ObjectLayer MOVING = 1;
    static constexpr JPH::uint NUM_LAYERS = 2;
}

namespace BroadPhaseLayers {
    static constexpr JPH::BroadPhaseLayer NON_MOVING(0);
    static constexpr JPH::BroadPhaseLayer MOVING(1);
    static constexpr JPH::uint NUM_LAYERS = 2;
}

class BPLayerInterfaceImpl final : public JPH::BroadPhaseLayerInterface {
public:
    BPLayerInterfaceImpl() {
        mObjectToBroadPhase[Layers::NON_MOVING] = BroadPhaseLayers::NON_MOVING;
        mObjectToBroadPhase[Layers::MOVING] = BroadPhaseLayers::MOVING;
    }

    virtual JPH::uint GetNumBroadPhaseLayers() const override { return BroadPhaseLayers::NUM_LAYERS; }
    virtual JPH::BroadPhaseLayer GetBroadPhaseLayer(JPH::ObjectLayer inLayer) const override { return mObjectToBroadPhase[inLayer]; }

#if defined(JPH_EXTERNAL_PROFILE) || defined(JPH_PROFILE_ENABLED)
    virtual const char* GetBroadPhaseLayerName(JPH::BroadPhaseLayer inLayer) const override {
        switch ((JPH::BroadPhaseLayer::Type)inLayer) {
        case (JPH::BroadPhaseLayer::Type)BroadPhaseLayers::NON_MOVING: return "NON_MOVING";
        case (JPH::BroadPhaseLayer::Type)BroadPhaseLayers::MOVING: return "MOVING";
        default: return "INVALID";
        }
    }
#endif
private:
    JPH::BroadPhaseLayer mObjectToBroadPhase[Layers::NUM_LAYERS];
};

class ObjectVsBroadPhaseLayerFilterImpl : public JPH::ObjectVsBroadPhaseLayerFilter {
public:
    virtual bool ShouldCollide(JPH::ObjectLayer inLayer1, JPH::BroadPhaseLayer inLayer2) const override {
        if (inLayer1 == Layers::NON_MOVING) return inLayer2 == BroadPhaseLayers::MOVING;
        return true;
    }
};

class ObjectLayerPairFilterImpl : public JPH::ObjectLayerPairFilter {
public:
    virtual bool ShouldCollide(JPH::ObjectLayer inLayer1, JPH::ObjectLayer inLayer2) const override {
        if (inLayer1 == Layers::NON_MOVING) return inLayer2 == Layers::MOVING;
        return true;
    }
};

class PhysicsManager {
public:
    PhysicsManager() = default;
    ~PhysicsManager();

    void init();

    template <typename PhysicsUpdateFunc>
    void update(float deltaTime, PhysicsUpdateFunc func);

    JPH::BodyID createBox(JPH::RVec3 position, JPH::Vec3 halfExtent, JPH::EMotionType motionType, JPH::ObjectLayer layer);
    JPH::BodyID createSphere(JPH::RVec3 position, float radius, JPH::EMotionType motionType, JPH::ObjectLayer layer);
    JPH::BodyID createCapsule(JPH::RVec3 position, float halfHeight, float radius, JPH::EMotionType motionType, JPH::ObjectLayer layer);

    JPH::PhysicsSystem* getSystem() { return mPhysicsSystem; }
    JPH::BodyInterface& getBodyInterface() { return mPhysicsSystem->GetBodyInterface(); }

private:
    JPH::PhysicsSystem* mPhysicsSystem = nullptr;
    JPH::TempAllocatorImpl* mTempAllocator = nullptr;
    JPH::JobSystemThreadPool* mJobSystem = nullptr;

    BPLayerInterfaceImpl* mBpInterface = nullptr;
    ObjectVsBroadPhaseLayerFilterImpl* mObjVsBpFilter = nullptr;
    ObjectLayerPairFilterImpl* mObjPairFilter = nullptr;
};

void PhysicsManager::init() {
    JPH::RegisterDefaultAllocator();
    JPH::Factory::sInstance = new JPH::Factory();
    JPH::RegisterTypes();

    mTempAllocator = new JPH::TempAllocatorImpl(64 * 1024 * 1024);
    mJobSystem = new JPH::JobSystemThreadPool(JPH::cMaxPhysicsJobs, JPH::cMaxPhysicsBarriers, (int)std::thread::hardware_concurrency() - 1);

    mBpInterface = new BPLayerInterfaceImpl();
    mObjVsBpFilter = new ObjectVsBroadPhaseLayerFilterImpl();
    mObjPairFilter = new ObjectLayerPairFilterImpl();

    mPhysicsSystem = new JPH::PhysicsSystem();
    mPhysicsSystem->Init(10240, 32, 65536, 65536, *mBpInterface, *mObjVsBpFilter, *mObjPairFilter);

    JPH::PhysicsSettings settings = mPhysicsSystem->GetPhysicsSettings();
    settings.mNumVelocitySteps = 8;
    settings.mNumPositionSteps = 4;
    mPhysicsSystem->SetPhysicsSettings(settings);
}

template <typename PhysicsUpdateFunc>
void PhysicsManager::update(float deltaTime, PhysicsUpdateFunc func) {
    const float physicsStep = 1.0f / 120.0f;
    if (deltaTime > 0.1f) deltaTime = 0.1f;

    static float accumulator = 0.0f;
    accumulator += deltaTime;

    int stepsMade = 0;
    const int maxStepsPerFrame = 4;

    while (accumulator >= physicsStep && stepsMade < maxStepsPerFrame) {
        mPhysicsSystem->Update(physicsStep, 1, mTempAllocator, mJobSystem);
        func();
        accumulator -= physicsStep;
        stepsMade++;
    }

    if (accumulator > physicsStep) {
        accumulator = 0.0f;
    }
}

JPH::BodyID PhysicsManager::createBox(JPH::RVec3 position, JPH::Vec3 halfExtent, JPH::EMotionType motionType, JPH::ObjectLayer layer) {
    JPH::BodyInterface& bodyInterface = mPhysicsSystem->GetBodyInterface();
    JPH::BoxShapeSettings shapeSettings(halfExtent);
    JPH::ShapeRefC shape = shapeSettings.Create().Get();

    JPH::BodyCreationSettings settings(shape, position, JPH::Quat::sIdentity(), motionType, layer);
    settings.mFriction = 1.0f;

    return bodyInterface.CreateAndAddBody(settings, JPH::EActivation::Activate);
}

JPH::BodyID PhysicsManager::createSphere(JPH::RVec3 position, float radius, JPH::EMotionType motionType, JPH::ObjectLayer layer) {
    JPH::BodyInterface& bodyInterface = mPhysicsSystem->GetBodyInterface();
    JPH::SphereShapeSettings shapeSettings(radius);
    JPH::ShapeRefC shape = shapeSettings.Create().Get();

    JPH::BodyCreationSettings settings(shape, position, JPH::Quat::sIdentity(), motionType, layer);

    return bodyInterface.CreateAndAddBody(settings, JPH::EActivation::Activate);
}

JPH::BodyID PhysicsManager::createCapsule(JPH::RVec3 position, float halfHeight, float radius, JPH::EMotionType motionType, JPH::ObjectLayer layer) {
    JPH::BodyInterface& bodyInterface = mPhysicsSystem->GetBodyInterface();
    JPH::CapsuleShapeSettings shapeSettings(halfHeight, radius);
    JPH::ShapeRefC shape = shapeSettings.Create().Get();

    JPH::BodyCreationSettings settings(shape, position, JPH::Quat::sIdentity(), motionType, layer);
    settings.mAllowedDOFs = JPH::EAllowedDOFs::TranslationX | JPH::EAllowedDOFs::TranslationY | JPH::EAllowedDOFs::TranslationZ;
    settings.mFriction = 0.0f;

    return bodyInterface.CreateAndAddBody(settings, JPH::EActivation::Activate);
}

PhysicsManager::~PhysicsManager() {
    delete mPhysicsSystem;
    delete mJobSystem;
    delete mTempAllocator;
    delete mBpInterface;
    delete mObjVsBpFilter;
    delete mObjPairFilter;
    delete JPH::Factory::sInstance;
}