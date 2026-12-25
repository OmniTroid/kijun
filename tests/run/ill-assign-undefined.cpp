// expect: ill-formed
// [basic.def.odr]/12: an assignment operator that is called is defined (no diagnostic required)
struct S { int i; S& operator=(const S&); }; int main() { S a{1}, b{2}; a = b; return a.i; }
