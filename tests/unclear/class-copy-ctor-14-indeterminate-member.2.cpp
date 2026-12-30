// dynamic storage: Clang 21.1.8 and GCC 16.2.0 exit 0, MemorySanitizer no report; kijun: undefined behavior.
// the same with dynamic storage duration: the member y has an indeterminate value
struct A { int x, y; };
int main() { A* p = new A; p->x = 0; A b = *p; int r = b.x; delete p; return r; }
