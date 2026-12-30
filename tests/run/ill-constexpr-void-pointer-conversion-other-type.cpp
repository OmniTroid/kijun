// expect: ill-formed
// [expr.const.core]/2 (S70; before, not checked in the constant mode, so the static_assert was accepted): the conversion from void*
// to unsigned* of a pointer to an int, a type not similar to unsigned int, is not a core constant expression
constexpr int f() { int x = 1; unsigned* p = static_cast<unsigned*>(static_cast<void*>(&x)); return (int)*p; }
static_assert(f() == 1);
int main() { return 0; }
