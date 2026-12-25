// expect: undefined: use of an object outside its lifetime [basic.life]
// [class.temporary]/4, /6: a temporary bound to a reference parameter lives until the end of the full-expression
struct S { int a; }; S f() { return {4}; } const int& id(const int& x) { return x; } int main() { const int& r = id(f().a); return r; }
