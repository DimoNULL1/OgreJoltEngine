#pragma once
#include "Physics.hpp"

class PhysicsGrabber {
private:
    JPH::BodyID m_targetBody;
    float m_holdDistance = 0.0f;
    float m_frequency = 8.0f;
    float m_damping = 1.0f;
    bool m_isActive = false;

public:
    PhysicsGrabber() = default;

    void update(PhysicsManager& physics, const JPH::RVec3& rayOrigin, const JPH::RVec3& rayDirection, float maxGrabDist, JPH::BodyID ownerBody, bool wantGrab) {
        auto& bi = physics.getBodyInterface();

        if (!wantGrab) {
            m_isActive = false;
            m_targetBody = JPH::BodyID();
            return;
        }

        if (!m_isActive) {
            // Пытаемся спизидить
            JPH::IgnoreSingleBodyFilter filter(ownerBody);
            JPH::RayCastResult hit;
            JPH::RRayCast ray;
            ray.mOrigin = rayOrigin;
            ray.mDirection = rayDirection * maxGrabDist;

            if (physics.getSystem()->GetNarrowPhaseQuery().CastRay(ray, hit, {}, {}, { filter })) {
                if (bi.GetMotionType(hit.mBodyID) != JPH::EMotionType::Static) {
                    m_targetBody = hit.mBodyID;
                    m_holdDistance = hit.mFraction * maxGrabDist;
                    m_isActive = true;
                    bi.ActivateBody(m_targetBody);
                }
            }
        }
        else {
            // Удерживаем 
            if (!m_targetBody.IsInvalid()) {
                JPH::RVec3 targetPos = rayOrigin + rayDirection * m_holdDistance;
                JPH::RVec3 currentPos = bi.GetPosition(m_targetBody);

                JPH::Vec3 currentVel = bi.GetLinearVelocity(m_targetBody);
                JPH::Vec3 displacement = targetPos - currentPos;

                float dt = 1.0f / 60.0f;
                float omega = 2.0f * JPH::JPH_PI * m_frequency;
                float k = omega * omega;
                float c = 2.0f * omega * m_damping;

                JPH::Vec3 acceleration = k * displacement - c * currentVel;
                JPH::Vec3 newVel = currentVel + acceleration * dt;

                float maxMoveSpeed = 150.0f;
                if (newVel.LengthSq() > maxMoveSpeed * maxMoveSpeed) {
                    newVel = newVel.Normalized() * maxMoveSpeed;
                }

                bi.SetMotionType(m_targetBody, JPH::EMotionType::Dynamic, JPH::EActivation::Activate);
                bi.SetLinearVelocity(m_targetBody, newVel);

                // Шоб не кувыркался
                JPH::Vec3 angularVel = bi.GetAngularVelocity(m_targetBody);
                bi.SetAngularVelocity(m_targetBody, angularVel * 0.85f);
            }
        }
    }

    void freezeTarget(PhysicsManager& physics, const JPH::RVec3& rayOrigin, const JPH::RVec3& rayDirection, float maxGrabDist, JPH::BodyID ownerBody) {
        auto& bi = physics.getBodyInterface();
        JPH::IgnoreSingleBodyFilter filter(ownerBody);
        JPH::RayCastResult hit;
        JPH::RRayCast ray;
        ray.mOrigin = rayOrigin;
        ray.mDirection = rayDirection * maxGrabDist;

        if (physics.getSystem()->GetNarrowPhaseQuery().CastRay(ray, hit, {}, {}, { filter })) {
            bi.SetMotionType(hit.mBodyID, JPH::EMotionType::Kinematic, JPH::EActivation::Activate);
            bi.SetLinearAndAngularVelocity(hit.mBodyID, JPH::Vec3::sZero(), JPH::Vec3::sZero());
        }
    }
};