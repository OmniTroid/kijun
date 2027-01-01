// [class.copy.ctor]/15 (cited as /14 when this probe was named) with [basic.indet]/2 (CWG2264): Clang 21.1.8 and GCC 16.2.0 -O0/-O2/sanitizers: exit 0;
// clang++ -fsanitize=memory (with and without -fsanitize-memory-param-retval): no report. kijun: erroneous behavior.
// CWG2264's example: a trivially copyable class with an uninitialized int member copied memberwise
struct A { int x, y; };
A passthrough(A a) { return a; }
int main() { A a; a.x = 0; return passthrough(a).x; }
