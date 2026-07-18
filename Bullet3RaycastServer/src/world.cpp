#include "world.h"

#include "BulletCollision/NarrowPhaseCollision/btRaycastCallback.h"

World::World()
{
	///collision configuration contains default setup for memory, collision setup. Advanced users can create their own configuration.
	m_collisionConfiguration = std::make_unique<btDefaultCollisionConfiguration>();

	///use the default collision dispatcher. For parallel processing you can use a diffent dispatcher (see Extras/BulletMultiThreaded)
	m_dispatcher = std::make_unique<btCollisionDispatcher>(m_collisionConfiguration.get());

	///btDbvtBroadphase is a good general purpose broadphase. You can also try out btAxis3Sweep.
	m_overlappingPairCache = std::make_unique<btDbvtBroadphase>();

	///the default constraint solver. For parallel processing you can use a different solver (see Extras/BulletMultiThreaded)
	m_solver = std::make_unique<btSequentialImpulseConstraintSolver>();

	m_dynamicsWorld = std::make_unique<btDiscreteDynamicsWorld>(
		m_dispatcher.get(),
		m_overlappingPairCache.get(),
		m_solver.get(),
		m_collisionConfiguration.get());
}

World::~World()
{
	clear();
}

int World::spawn(Scene& level)
{
	btTransform startTransform;
	startTransform.setIdentity();
	startTransform.setOrigin(btVector3(0, 0, 0));

	btScalar mass(0.f);

	std::vector<btCollisionShape*> colShapes = level.get_bvh_triangle_mesh_shapes();

	for (btCollisionShape* colShape : colShapes)
	{
		btRigidBody::btRigidBodyConstructionInfo rbInfo(mass, 0, colShape, btVector3(0, 0, 0));
		rbInfo.m_startWorldTransform = startTransform;
		auto body = std::make_unique<btRigidBody>(rbInfo);
		body->setUserPointer(colShape->getUserPointer());
		body->setRollingFriction(0);
		body->setSpinningFriction(0);
		body->setFriction(0);
		body->setAnisotropicFriction(colShape->getAnisotropicRollingFrictionDirection(), btCollisionObject::CF_ANISOTROPIC_ROLLING_FRICTION);

		m_dynamicsWorld->addRigidBody(body.get());
		m_rigidbodies.push_back(std::move(body));
	}

	return 0;
}

int World::clear()
{
	for (const auto& body : m_rigidbodies)
	{
		m_dynamicsWorld->removeRigidBody(body.get());
	}

	m_rigidbodies.clear();

	return 0;
}

btCollisionWorld::AllHitsRayResultCallback World::raycast(btVector3 from, btVector3 to)
{
#ifndef COLLISION_SINGLE_THREADED
	std::lock_guard<std::mutex> lock(m_raycastMutex);
#endif
	//kF_UseGjkConvexRaytest flag is now enabled by default, use the faster but more approximate algorithm
	btCollisionWorld::AllHitsRayResultCallback allResults(from, to);
	allResults.m_flags |= btTriangleRaycastCallback::kF_KeepUnflippedNormal;
	allResults.m_flags |= btTriangleRaycastCallback::kF_UseSubSimplexConvexCastRaytest;

	m_dynamicsWorld->rayTest(from, to, allResults);

	return allResults;
}
