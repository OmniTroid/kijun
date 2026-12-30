// expect: undefined: access to an object after an explicit destructor call or a pseudo-destructor call ended its lifetime [basic.life]/8
// [basic.life]/8 (S61): an assignment to an object whose lifetime a pseudo-destructor call ended; it is not a union member, so no
// object is created ([class.union.general]/5)
using I = int;
int main() { int i = 1; i.~I(); i = 2; return i; }
