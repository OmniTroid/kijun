// expect: undefined: access to an object after an explicit destructor call or a pseudo-destructor call ended its lifetime [basic.life]/8
// [expr.call]/4, [basic.life]/2, /8 (S61): a read of an object whose lifetime a pseudo-destructor call ended
using I = int;
int main() { int i = 1; i.~I(); return i; }
