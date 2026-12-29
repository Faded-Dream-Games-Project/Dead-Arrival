#ifndef PHYSICS_H
#define PHYSICS_H
#include "game.h"

#define PHYSICS_STEP    (1.f/120.f)
#define PHYSICS_GRAVITY 14.f
#define IMPULSE_SCALE   2.45f
#define JOINT_STIFFNESS .87f
#define MAX_RAGDOLLS    16
#define SLEEP_TIME      3.25f
#define CLEANUP_TIME    10.f
#define MAX_CONTACT_BOXES (MAX_MAP_BOXES+MAX_PERKS+MAX_DOORS+MAX_MYSTERY_BOXES+1)

typedef struct Point {
    Vector3 pos, prev;
} Point;

typedef struct Surroundings {
    BoundingBox boxes[MAX_CONTACT_BOXES];
    int count;
} Surroundings;

void physics_nearby(Surroundings *walls, Vector3 center, float extent);
void physics_advance(Point *p);
void physics_contact(Point *p, const Surroundings *walls, float radius);

enum Joint {
    HIPS, SPINE, CHEST, NECK, HEAD,
    ARM_R, ELBOW_R, WRIST_R, ARM_L, ELBOW_L, WRIST_L,
    THIGH_R, KNEE_R, BOOT_R, THIGH_L, KNEE_L, BOOT_L, JOINT_COUNT
};

bool zombie_capture(const Zombie *z, Transform *pose);
static inline int joint_group(int joint)
{
    if (joint==HEAD) return LOST_HEAD;
    return joint<ARM_R ? 0 : 1 << ((joint-ARM_R)/3);
}

void zombie_pose_injury(const Zombie *z, Transform *pose);
void zombie_mark(Zombie *z, const Transform *pose, int joint, Vector3 hit, Vector3 direction);
void zombie_draw_ragdoll(Transform *pose, int outfit, Color color, const DamageSkin *skin);
void sever_part(const Zombie *z, const Transform *pose, int group, Vector3 direction);
void zombie_draw_part(Transform *pose, int outfit, int group, Color color);
void corpse_impact(const Zombie *z, Vector3 at, Vector3 impulse, bool head);
#endif
