// expect: ill-formed
// [dcl.pre]/13, [conv.general]/4: a scoped enumeration is not contextually converted to bool ([conv.bool])
enum class F { f0, f1 };
static_assert(F::f1);
int main() { return 0; }
