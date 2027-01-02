// expect: exit 0
// [class.copy.ctor]/8, /10, [expr.prim.id.unqual]/15 (S91, lifted from S90's stop): the same, for a move-eligible returned local
struct S { int&& r; }; S f(int& i) { S s{static_cast<int&&>(i)}; return s; } int main() { int i = 3; return f(i).r - 3; }
