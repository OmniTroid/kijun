// expect: exit 0
// [basic.start.dynamic], [expr.const.core]/2 (S67): a namespace-scope pointer initialized by a call of operator new, which is
// not constexpr, is dynamically initialized
void* g = operator new(16);
int main() { int r = g != nullptr ? 0 : 1; operator delete(g); return r; }
