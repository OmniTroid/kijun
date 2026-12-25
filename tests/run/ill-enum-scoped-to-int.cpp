// expect: ill-formed
// [conv.integral]/1: a scoped enumeration does not convert
enum class E { a }; int main() { int i = E::a; return i; }
