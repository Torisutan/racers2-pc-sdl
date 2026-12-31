#ifndef LR2_BACKGROUNDSIDES_H
#define LR2_BACKGROUNDSIDES_H

// Port: what a screen wider than 4:3 shows beside the background of the menus. The four backgrounds are drawings of bricks on a regular
// grid, so the bricks can be read from the picture and drawn on in the same grid beyond its edges.

// One texture for both sides. Its left half ends OVERLAP texels inside the picture, which has SIZE of them in each direction, its right
// half begins as far inside. The outermost columns of both halves are not to be drawn, a graphics card mixes them with those beside them.
struct sBackgroundSides {
    enum { SIZE = 512, OVERLAP = 6 };
};

// The sides of the background that this texture is a part of; they are made when they are asked for first. -1 if it is no background, or
// not the picture of the original.
int GetBackgroundSides(int texture);
void RemoveBackgroundSides();

#endif // LR2_BACKGROUNDSIDES_H
