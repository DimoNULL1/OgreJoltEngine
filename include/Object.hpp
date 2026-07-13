#pragma once

#include <OgreItem.h>
#include <OgreSceneNode.h>
#include <Jolt/Physics/Body/BodyID.h>
#include <Jolt/Physics/Body/BodyInterface.h>

#include "Init.hpp"
#include "Physics.hpp"
#include "PhysicsGrabber.hpp"

struct PlayerActions {
    bool moveForward = false;
    bool moveBackward = false;
    bool moveLeft = false;
    bool moveRight = false;
    bool jump = false;
    bool grab = false;
    bool freeze = false;
};

class GameObject {
protected:
    Ogre::Item* mItem = nullptr;
    Ogre::SceneNode* mNode = nullptr;
    JPH::BodyID mBodyId;
    PhysicsManager* mPhysics = nullptr;

public:
    GameObject(PhysicsManager& physics, Engine& engine, const Ogre::String& modelName)
        : mPhysics(&physics)
    {
        Ogre::String fullName = modelName + ".mesh";
        mItem = engine.sceneMgr->createItem(fullName, Ogre::ResourceGroupManager::AUTODETECT_RESOURCE_GROUP_NAME, Ogre::SCENE_DYNAMIC);
        mNode = engine.sceneMgr->getRootSceneNode(Ogre::SCENE_DYNAMIC)->createChildSceneNode(Ogre::SCENE_DYNAMIC);
        mNode->attachObject(mItem);
    }

    virtual ~GameObject() = default;

    virtual void Update() {
        if (!mPhysics) return;
        auto& bi = mPhysics->getBodyInterface();
        JPH::RVec3 pos = bi.GetPosition(mBodyId);
        JPH::Quat rot = bi.GetRotation(mBodyId);

        mNode->setPosition(pos.GetX(), pos.GetY(), pos.GetZ());
        mNode->setOrientation(rot.GetW(), rot.GetX(), rot.GetY(), rot.GetZ());
    }

    void SetPosition(JPH::RVec3 pos) {
        if (mPhysics) {
            mPhysics->getBodyInterface().SetPosition(mBodyId, pos, JPH::EActivation::Activate);
        }
    }

    JPH::RVec3 GetPosition() const {
        if (mPhysics) {
            return mPhysics->getBodyInterface().GetPosition(mBodyId);
        }
        return JPH::RVec3::sZero();
    }
};

class ObjectBox : public GameObject {
public:
    ObjectBox(PhysicsManager& physics, Engine& engine, bool isStatic, const Ogre::String& modelName)
        : GameObject(physics, engine, modelName)
    {
        mItem->setCastShadows(true);
        Ogre::Aabb aabb = mItem->getLocalAabb();
        Ogre::Vector3 fullSize = aabb.getSize();
        JPH::Vec3 halfSize(fullSize.x * 0.5f, fullSize.y * 0.5f, fullSize.z * 0.5f);
        JPH::RVec3 startPos(mNode->getPosition().x, mNode->getPosition().y, mNode->getPosition().z);
        mBodyId = mPhysics->createBox(startPos, halfSize, isStatic ? JPH::EMotionType::Kinematic : JPH::EMotionType::Dynamic, isStatic ? Layers::NON_MOVING : Layers::MOVING);
    }
};

class ObjectSphere : public GameObject {
public:
    ObjectSphere(PhysicsManager& physics, Engine& engine, bool isStatic, const Ogre::String& modelName)
        : GameObject(physics, engine, modelName)
    {
        Ogre::Aabb aabb = mItem->getLocalAabb();
        Ogre::Vector3 fullSize = aabb.getSize();
        float radius = fullSize.y * 0.5f;
        JPH::RVec3 startPos(mNode->getPosition().x, mNode->getPosition().y, mNode->getPosition().z);
        mBodyId = mPhysics->createSphere(startPos, radius, isStatic ? JPH::EMotionType::Kinematic : JPH::EMotionType::Dynamic, isStatic ? Layers::NON_MOVING : Layers::MOVING);
    }
};

class ObjectPlayer : public GameObject {
private:
    float m_speedMul = 5000.0f;
    float m_maxSpeed = 20.0f;
    float m_jumpForce = 30000.0f;
    float m_reachDistance = 100.0f;
    PhysicsGrabber m_grabber;

public:
    ObjectPlayer(PhysicsManager& physics, Engine& engine, bool isStatic, const Ogre::String& modelName)
        : GameObject(physics, engine, modelName)
    {
        Ogre::Aabb aabb = mItem->getLocalAabb();
        Ogre::Vector3 fullSize = aabb.getSize();
        float halfHeight = fullSize.y * 0.25f;
        float radius = fullSize.x * 0.5f;
        JPH::RVec3 startPos(mNode->getPosition().x, mNode->getPosition().y, mNode->getPosition().z);
        mBodyId = mPhysics->createCapsule(startPos, halfHeight, radius, isStatic ? JPH::EMotionType::Kinematic : JPH::EMotionType::Dynamic, isStatic ? Layers::NON_MOVING : Layers::MOVING);
    }

    void handleInputAndPhysics(PhysicsManager& physics, const PlayerActions& actions, const Ogre::Vector3& camDir, const Ogre::Vector3& camRight, const Ogre::Vector3& camPos) {
        auto& bi = physics.getBodyInterface();

        JPH::Vec3 vel = bi.GetLinearVelocity(mBodyId);
        vel.SetX(vel.GetX() * 0.97f);
        vel.SetZ(vel.GetZ() * 0.97f);
        bi.SetLinearVelocity(mBodyId, vel);

        JPH::RVec3 joltCamDir(camDir.x, camDir.y, camDir.z);
        JPH::RVec3 joltCamPos(camPos.x, camPos.y, camPos.z);

        m_grabber.update(physics, joltCamPos, joltCamDir, m_reachDistance, mBodyId, actions.grab);

        if (actions.freeze) {
            m_grabber.freezeTarget(physics, joltCamPos, joltCamDir, m_reachDistance, mBodyId);
        }

        Ogre::Vector3 moveDir = Ogre::Vector3::ZERO;
        if (actions.moveForward)  moveDir += camDir;
        if (actions.moveBackward) moveDir -= camDir;
        if (actions.moveRight)    moveDir += camRight;
        if (actions.moveLeft)     moveDir -= camRight;

        if (moveDir.squaredLength() > 0.00001f) {
            moveDir.normalise();
            JPH::RVec3 horVel = bi.GetLinearVelocity(mBodyId);
            horVel.SetY(0);
            if (horVel.LengthSq() < m_maxSpeed * m_maxSpeed) {
                bi.AddImpulse(mBodyId, JPH::RVec3(moveDir.x * m_speedMul, 0, moveDir.z * m_speedMul));
            }
        }

        if (actions.jump) {
            JPH::IgnoreSingleBodyFilter filter(mBodyId);
            JPH::RayCastResult hit;
            JPH::RRayCast ray;
            ray.mOrigin = bi.GetPosition(mBodyId);
            ray.mDirection = JPH::RVec3(0, -1.3f, 0);

            if (physics.getSystem()->GetNarrowPhaseQuery().CastRay(ray, hit, {}, {}, { filter })) {
                bi.AddImpulse(mBodyId, JPH::RVec3(0, m_jumpForce, 0));
            }
        }
    }

    void updateCamera(Ogre::Camera* cam) {
        if (mPhysics) {
            JPH::RVec3 pPos = mPhysics->getBodyInterface().GetPosition(mBodyId);
            cam->setPosition(pPos.GetX(), pPos.GetY() + 1.3f, pPos.GetZ());
        }
    }
};