#ifndef LR2_EFFECT_RENDERER_H
#define LR2_EFFECT_RENDERER_H

// PS2 cEffectRenderer: abstract, vtable-only base of particle effects.
// PC shared vtable 0x00532a3c; Dust Puffs and Flame Trail derived tables
// confirm five slots. ExplosionRenderer adds Reinitialise at slot 5.
struct cEffectRenderer {
    virtual void Initialise() = 0;
    virtual int Update() = 0;
    virtual void Render() = 0;
    virtual void RenderDirectly(void *) {}
    virtual void Shutdown() = 0;
    virtual ~cEffectRenderer() {}   // the port: retail has no destructor in the table
};

#endif
