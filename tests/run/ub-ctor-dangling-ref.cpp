// expect: undefined: use of an object outside its lifetime [basic.life]
// [basic.life]/7: a reference member bound to an object whose lifetime ended
struct S { const int& r; S(const int& x) : r(x) {} }; int main() { S* p; S s(1); return s.r; }
