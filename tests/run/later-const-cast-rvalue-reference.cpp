// expect: not in the reference yet
// [expr.const.cast]/4: const_cast<T&&>, with rvalue references, is outside the subset
int main() { const int c = 1; int&& r = const_cast<int&&>(c); return r - 1; }
