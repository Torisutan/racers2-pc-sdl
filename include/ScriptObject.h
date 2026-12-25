#ifndef LR2_SCRIPTOBJECT_H
#define LR2_SCRIPTOBJECT_H

// What a word in a script stands for: an object of the world, or if there is none of that name, the number of an actor of the
// script. Retail keeps both in one int and takes values up to 12 as an actor, so "nothing" is actor 0 there too.
struct sScriptObject {
    struct cObject *object;
    int             actor;

    sScriptObject() : object(0), actor(0) {}
    bool IsActor() const { return object == 0 && actor >= 0 && actor < 12; }
};

#endif // LR2_SCRIPTOBJECT_H
