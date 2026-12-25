// Weapon Icespikes.cpp — cWeaponIcespikes (the ice-spikes power-up, a cLegoWeapon subclass). PS2 twin
// Weapon Icespikes.cpp / cWeaponIcespikes. Stringless class anchored by GetObjectSize = `mov eax,0x9f8; ret`
// (unique @0x485d20); the constructor installs primary vtable 0x005337b4.

#ifndef WEAPONICESPIKES_H
#define WEAPONICESPIKES_H
#include "LayoutCheck.h"

struct cLegoRacer;

#include "LegoWeapon.h"   // real base: cLegoWeapon (replaces the Base* forwarders)
#include "RenderQuad.h"   // sQuadVertex
#include "TextureUV.h"

// The head of a DrawBatch(3) record, as in sRenderQuad but with the kind passed in (0x00485d00). Names [inferred].
struct sRenderPrimitive {
    int            m_kind;     // +0x00  0 for a triangle, 2 for a quad
    int            m_mode;     // +0x04
    unsigned short m_flags;    // +0x08
    unsigned short m_unk0a;    // +0x0a
    int            m_material; // +0x0c

    sRenderPrimitive(int kind);   // 0x00485d00, in Weapon Icespikes.cpp: called, never inlined
};

// A shard's corner: sQuadVertex with its texture coordinate as one cTextureUV, which InitialiseObject 0x00485d40 copies whole.
// Name [inferred].
struct sTriangleVertex {
    Vector     pos;            // +0x00
    cBGRA      colour;         // +0x0c
    cTextureUV uv;             // +0x10
};
LR2_CHECK(sizeof(sTriangleVertex) == 0x18);

// A triangle: the cWeaponIcespikes ctor 0x00485c90 builds kind 0 and three vertices. Name [inferred].
struct sRenderTriangle : sRenderPrimitive {
    sTriangleVertex v[3];      // +0x10

    sRenderTriangle() : sRenderPrimitive(0) {}
};

// One ice shard (stride 0x84): a render triangle followed by ShatterSpike's per-shard motion. Layout from
// ShatterSpike 0x00486700 (centre @+0x58, corners -> v[i].pos, angular velocity @+0x70..+0x78,
// spin sine/cosine @+0x7c/+0x80) and Render 0x004864c0 (DrawBatch(3, 0, &shard, 0x64) per record). Names [inferred].
struct sIceShard {
    sRenderTriangle m_triangle;   // +0x00
    Vector      m_centre;      // +0x58
    char        _unk64[0x70 - 0x64];
    Vector      m_velocity;    // +0x70  random (+/-3, +/-6, +/-3); UpdateObject moves the shard by it and adds
                               //        gravity to .y, so it is LINEAR (was m_angVel) [inferred]
    float       m_spinSin;     // +0x7c
    float       m_spinCos;     // +0x80
};
LR2_CHECK(sizeof(sIceShard) == 0x84);
extern sInitLegoWeapon DefaultLWIcespikesInit;   // 0x005740a8

struct cWeaponIcespikes : cLegoWeapon {
    // PS2 m_ShardPositions__16cWeaponIcespikes.
    static Vector m_ShardPositions[16][4];   // 0x005741c0
    // Secondary (cMobilePhysics) vtable 0x00533764: slot 11 -> `@88@` thunk 0x00486a80 (target 0x00486a70, also PRIMARY slot 8);
    // slot 12 -> thunk 0x0048d9f0 -> 0x00473140, which returns 0 where cGeneralMobile::PreparePhysics 0x004bcf20 does not.
    virtual int UpdatePhysics();     // secondary slot 11 -> @88@ thunk 0x00486a80
    virtual int PreparePhysics();    // slot 9, 0x00473140 (folded); secondary slot 12 -> 0x0048d9f0 (folded)
    // Defined in the .cpp purely to force vtable emission -- a converted BASE alone emits nothing.
    cWeaponIcespikes(struct sInitLegoWeapon *init);
    virtual int   GetObjectSize() { return 0x9f8; }             // 0x00485d20 (PS2 cWeaponIcespikes::GetObjectSize) -- return 0x9f8
    float GetTotalWeaponEffectTime();  // 0x00485d30 (PS2 cWeaponIcespikes::GetTotalWeaponEffectTime) -- return 1.0f
    void  InitialiseObject();                  // 0x00485d40 (PS2 0x00362f40) slot 4
    void  ShutDownObject();                    // 0x00485f90 (slot 7)
    void  ActivateWeapon(cLegoRacer *racer);   // 0x00488b00 (PS2 0x003632c0)
    void  UseWeapon();                         // 0x00485fb0 (PS2 0x003632f0)
    int   DropASpike();                        // 0x00486510 (PS2 0x00363ae0)
    void  DeactivateWeapon();                  // 0x00486030 (PS2 0x00363410)
    void  ShatterSpike();              // 0x00486700 (PS2 ShatterSpike__16cWeaponIcespikesFv)
    // 0x00486a20 (PS2 PreventCollisionImpulse__16cWeaponIcespikesFP14cCollisionInfo). Override of
    // cMobilePhysics slot 13 (secondary-only virtual): `this` = the +0x58 subobject.
    int   PreventCollisionImpulse(struct cCollisionInfo *info);   // 0x00486a20
    // 0x004864c0 (vtable slot 12; PS2 Render__16cWeaponIcespikesFv 0x363a40). Only while the weapon is in
    // state 4 with more than one spike left: 2..4 spikes fall back to the plain cObject::Render, 5 or more
    // draws the 16-element spike batch at +0x198 (stride 0x84).
    void  Render();
    virtual int ReInitialisable() { return 0; }   // slot 5, 0x00403910 (folded)
    int   UpdateObject(float dt);      // 0x00486080 (PS2 UpdateObject__16cWeaponIcespikesFf 0x003634f0)

    static int m_PositionsSet;         // 0x005740a0  the first InitialiseObject 0x00485d40 fills the shard table and sets it
    static const float m_RiseTime;         // 0x0053373c
    static const float m_HoldTime;         // 0x00533740
    static const float m_MeltTime;         // 0x00533744
    static const float m_ShatterTime;      // 0x00533748
    static const float m_MaxHeight;        // 0x0053374c
    static const float m_FudgeVertical;    // 0x00533750  how far the stump sinks in
    static const float m_ShardSizeRandom;  // 0x00533754
    static const float m_ShardVelMax;      // 0x00533758
    static const float m_ShardMaxRot;      // 0x0053375c
    static const float m_ShardBaseRadius;  // 0x00533760
    int        m_texture;              // +0x194  icecrystal.tga
    sIceShard  m_shards[16];           // +0x198  (16 x 0x84)
    float      m_height;               // +0x9d8  spike height above m_basePos: grows, holds, shrinks [inferred]
    Vector     m_basePos;              // +0x9dc  ground position; jittered while growing [inferred]
    Vector     m_spikePos;             // +0x9e8  spike world position (ShatterSpike adds it to every corner) [inferred]
    cBGRA      m_colour;               // +0x9f4  shard fade colour, copied to every shard vertex [inferred]
                                       //         (object size 0x9f8, GetObjectSize)
};
LR2_CHECK(sizeof(cWeaponIcespikes) == 0x9f8);

#endif // WEAPONICESPIKES_H
