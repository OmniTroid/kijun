// expect: not in the reference yet
// [expr.cast]/4: (long*)&c for a const int is a reinterpret_cast followed by a const_cast
const int c = 0;
int main() { long* p = (long*)&c; return p == nullptr; }
