// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [class.copy.ctor]/15: the implicit copy constructor copies member by member, so it reads each
struct S { int a, b; }; int main() { S s; s.a = 1; S t = s; return t.a; }
