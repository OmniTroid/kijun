// expect: not in the reference yet
// [expr.reinterpret.cast]: reinterpret_cast is outside the subset
int i;
int main() { long* p = reinterpret_cast<long*>(&i); return p == nullptr; }
