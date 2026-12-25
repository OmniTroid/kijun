// expect: ill-formed
// [conv.fpint]/2: only an unscoped enumeration converts implicitly
enum class S { X };
int main() { double d = S::X; return d; }
