#include "ScSphere.h"
#include "CollisionSystem.h"
#include <math.h>
#include "MathsConstants.h"
#pragma intrinsic(sqrt)

// PC 0x00509760, PAL 0x0022a540.
int scSphere::RayIntersect(const Vector &origin, const Vector &direction, cCollisionInfo &contact)
{
    Vector offset = origin;
    offset -= centre;
    float a = direction.x * direction.x + direction.y * direction.y + direction.z * direction.z;
    // The same quadratic as FindCollisionDepth below, summed in the same order.
    float b = offset.z * direction.z;
    b += offset.x * direction.x;
    b += offset.y * direction.y;
    b *= 2.0f;
    float c = offset.GetLengthSquared() - radiusSquared;
    float discriminant = b * b - 4.0f * a * c;
    if (discriminant < 0.0f)
        return 0;
    {
        float distance = (-b - (float)sqrt(discriminant)) / (2.0f * a);
        if (distance <= contact.dist && distance >= 0.0f) {
            contact.triangleFeature = 0;
            contact.dist = distance;
            contact.hitPoint = origin;
            contact.hitPoint.AddScaled(distance, direction);
            contact.normal = contact.hitPoint;
            contact.normal -= centre;
            float size = radius;   // [inferred] the PC loads the radius before the 1.0f it divides
            contact.normal *= 1.0f / size;
            contact.normalCopy = contact.normal;
            return 1;
        }
    }
    return 0;
}

// PC 0x00509920, PAL 0x0022a750.
float scSphere::FindCollisionDepth(const Vector &point, const Vector &normal) const
{
    Vector offset = centre;
    offset.x -= point.x;
    offset.y -= point.y;
    offset.z -= point.z;
    float a = normal.x * normal.x + normal.y * normal.y + normal.z * normal.z;
    float b = normal.z * offset.z;
    b += normal.x * offset.x;
    b += normal.y * offset.y;
    b *= 2.0f;
    float c = offset.z * offset.z;
    c += offset.x * offset.x;
    c += offset.y * offset.y;
    c -= radiusSquared;
    float discriminant = b * b - 4.0f * a * c;
    if (discriminant < 0.0f)
        return 0.0f;
    float root = (float)sqrt(discriminant);
    float denominator = 2.0f * a;
    float first = (-b - root) / denominator;
    float second = (-b + root) / denominator;
    if (first < 0.0f)
        first = 0.0f;
    if (second < 0.0f)
        second = 0.0f;
    if (second >= first)
        second = first;
    return second;
}

// PC 0x00509a40, PAL 0x0022a870.
void scSphere::Transform(scPhysics *physics)
{
    centre *= physics->mat;
    centre += physics->pos;
}

// PC 0x00509600, PAL 0x0022a350 (scSphere.cpp).
int scSphere::Intersect(scSphere &other)
{
    float d = centre.x - other.centre.x;
    float dy = centre.y - other.centre.y;
    float flat = d * d + dy * dy;
    d = centre.z - other.centre.z;
    float distanceSquared = d * d + flat;
    float sumOfRadii = other.radius + radius;
    if (sumOfRadii * sumOfRadii < distanceSquared)
        return 0;
    if (distanceSquared < 1.0e-6f)
        return 0;

    float distance = (float)sqrt(distanceSquared);
    cCollisionInfo &contact = pCollisionManager->contacts[pCollisionManager->numContacts];
    contact.f4a &= ~2;
    contact.normal = centre;
    contact.normal -= other.centre;
    contact.normal *= 1.0f / distance;
    contact.normalCopy = contact.normal;
    contact.dist = sumOfRadii - distance;
    contact.hitPoint = centre;
    contact.hitPoint.AddScaled(-radius, contact.normalCopy);

    scCollisionManager *manager = pCollisionManager;
    if (manager->numContacts < 255)
        manager->numContacts++;
    return 1;
}
