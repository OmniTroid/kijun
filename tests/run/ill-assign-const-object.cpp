// expect: ill-formed
// [over.match.funcs.general]/4: a non-const assignment operator is not viable for a const object
struct S { int i; S& operator=(int) { return *this; } }; int main() { const S a{1}; a = 2; return a.i; }
