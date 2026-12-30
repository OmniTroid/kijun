// expect: undefined: access to an object after an explicit destructor call or a pseudo-destructor call ended its lifetime [basic.life]/8
// [basic.life]/8 (S61): `++` on a member of a class object whose lifetime a pseudo-destructor call ended
using I = int;
struct S { int m; };
int main() { S s{1}; s.m.~I(); ++s.m; return 0; }
