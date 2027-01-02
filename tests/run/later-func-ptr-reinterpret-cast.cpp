// expect: not in the reference yet
// [expr.reinterpret.cast]/6 (S92): a pointer to function converted to a pointer to function of another type, in C-style notation a
// reinterpret_cast
int g(int x) { return x; }
int main() { int (*p)(int) = g; long (*q)(int) = (long (*)(int))p; return q == nullptr; }
