// expect: undefined: access to an object after an explicit destructor call or a pseudo-destructor call ended its lifetime [basic.life]/8
// [basic.life]/2, /8 (S61): a read through a pointer to a member of an object of a class with a trivial destructor whose lifetime
// an explicit destructor call ended
struct S { int m; };
int main() { S t{3}; int* pm = &t.m; t.~S(); return *pm; }
