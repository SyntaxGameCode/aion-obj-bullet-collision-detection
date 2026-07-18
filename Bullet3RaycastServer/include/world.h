#pragma once

#include <memory>
#include <string>
#ifndef COLLISION_SINGLE_THREADED
#include <mutex>
#endif
#include <vector>

#include "btBulletDynamicsCommon.h"
#include "LinearMath/btVector3.h"

#include "scene.h"

class World
{
	std::vector<std::unique_ptr<btRigidBody>> m_rigidbodies;

	///collision configuration contains default setup for memory, collision setup. Advanced users can create their own configuration.
	std::unique_ptr<btDefaultCollisionConfiguration> m_collisionConfiguration;

	///use the default collision dispatcher. For parallel processing you can use a diffent dispatcher (see Extras/BulletMultiThreaded)
	std::unique_ptr<btCollisionDispatcher> m_dispatcher;

	///btDbvtBroadphase is a good general purpose broadphase. You can also try out btAxis3Sweep.
	std::unique_ptr<btBroadphaseInterface> m_overlappingPairCache;

	///the default constraint solver. For parallel processing you can use a different solver (see Extras/BulletMultiThreaded)
	std::unique_ptr<btSequentialImpulseConstraintSolver> m_solver;

	std::unique_ptr<btDiscreteDynamicsWorld> m_dynamicsWorld;
#ifndef COLLISION_SINGLE_THREADED
	std::mutex m_raycastMutex;
#endif

public:
    World();

    ~World();

    int spawn(Scene& level);

	int clear();

	btCollisionWorld::AllHitsRayResultCallback raycast(btVector3 from, btVector3 to);
};

