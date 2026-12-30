// expect: ill-formed
// [expr.new]/8, [conv.integral]/1 (S64): the bound is implicitly converted to std::size_t, and a scoped enumeration does not
// implicitly convert to it
enum class E { a = 2 };
int main() { int* p = new int[E::a]; delete[] p; return 0; }
