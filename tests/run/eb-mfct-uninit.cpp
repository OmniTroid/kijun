// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [basic.indet]/2: a member function reads a member that has an erroneous value
struct S { int v; int get() const { return v; } }; int main() { S s; return s.get(); }
