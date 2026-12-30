// expect: exit 0
// expect rtl: exit 0
// [expr.call]/8 (S67): the parameters of operator delete(void*, std::size_t), implicitly declared, initialized in the policy's
// order
extern "C" int putchar(int);
void* g(void* p) { putchar('p'); return p; }
unsigned long sz() { putchar('s'); return 4; }
int main() { void* p = operator new(4); operator delete(g(p), sz()); return 0; }
