// expect: not in the reference yet
// [expr.unary.noexcept]: the noexcept operator
int f();
int main() { return noexcept(f()) ? 1 : 0; }
