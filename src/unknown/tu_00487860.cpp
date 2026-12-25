// RESOLVED AND RETIRED 2026-08-13 (tick 13x). This placeholder TU no longer defines anything.
//
// OG FUN_00487860 is **cWeaponNemesis::DeactivateWeapon()** -- LR2.MAP names it outright
// (`DeactivateWeapon__14cWeaponNemesisFv`, Weapon Nemesis.cpp, PS2 0x002df360). The reconstruction now
// lives with the rest of its class in src/weapons/WeaponNemesis.cpp and is byte-matched.
//
// WHAT WAS WRONG HERE, because the reasoning is worth keeping: this file asserted the function was NOT a
// class method but an anonymous callback, on the evidence that its address appears once at 0x005338f8
// inside a record of {callback, 2 code-ptrs, floats 3.6f..10.0f}. That record is real -- but a method's
// address appearing in a dispatch/parameter table is a REGISTRATION of a real method, not evidence against
// one. Two things pointed the right way and were not followed up: the `mov ecx,esi` before
// `call 0x00481500` is a THISCALL into cLegoWeapon::DeactivateWeapon, i.e. a base-class call that only a
// member can make; and the address sits between cWeaponNemesis::ShutDownObject (0x00487690) and
// cWeaponNemesis::UpdateObject (0x004878b0), both already rowed to that class.
//
// The accompanying "~46.8% near-match floor" was the same incomplete transcription of the
// redundant-test-store idiom that produced the false floors at 13v and 13w -- the body omitted the
// never-taken inner re-test, so VC6 had nothing to emit.
//
// Kept as an empty file rather than deleted so the tu_* placeholder scheme's history stays legible.
