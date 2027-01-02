// expect: exit 0
// [expr.const.cast]/4: const_cast<T&&> of a glvalue, an xvalue of the same object (S90; before, not in the reference
// yet)
int main() { const int c = 1; int&& r = const_cast<int&&>(c); return r - 1; }
