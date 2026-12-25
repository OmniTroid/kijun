// expect: not in the reference yet
// [expr.prim.id.qual]: a name qualified by `::` alone, which names the global namespace
int x = 4;
int main() { int x = 1; return ::x + x; }
