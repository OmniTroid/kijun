// expect: undefined: use of an object outside its lifetime [basic.life]
// [basic.life]/8: a non-static member function called for the object a dangling reference result designates
struct S { int v; int get() const { return 1; } };
S& f() { S s{1}; S& q = s; return q; }
int main() { return f().get(); }
