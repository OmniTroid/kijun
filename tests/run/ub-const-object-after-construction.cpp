// expect: undefined
// [dcl.type.cv]/4: a modification of a const object through a pointer saved by its constructor, after the constructor ended ([class.ctor.general]/4)
struct S;
S* saved;
struct S { int a; S() : a(1) { saved = this; } };
int main() { const S s; saved->a = 2; return 0; }
