// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [class.copy.assign]/12: the implicit copy assignment reads each member
struct S { int a; double d; }; int main() { S s, t{}; s.a = 1; t = s; return t.a; }
