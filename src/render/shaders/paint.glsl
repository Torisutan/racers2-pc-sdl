// Light in caves, for paths of light and for probes. The caves of 2001 had it painted on their walls, mostly without a lamp that could have made it. Both only count for what comes
// from where no sky is seen: outside the sun and the sky are found, and would count twice.
#ifndef PAINT
#define PAINT
const float PAINTED = 2.0;      // so much of what is painted is light. What it reaches from there is found, and that is less than in 2001, when there was the same light everywhere
const float LEAST = 0.06;       // and so much is everywhere: one has to see where one drives
#endif
