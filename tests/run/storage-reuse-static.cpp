// expect: exit 5
// [basic.life]/2, /9, /10 (S69): an object with static storage duration whose storage a float reused, replaced again by an int
#include <new>
int g = 1;
int main() { float* f = new (&g) float(2.5f); int r = *f > 2; new (&g) int(4); return r + g; }
