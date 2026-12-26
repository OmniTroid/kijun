// expect: exit 5
// [expr.prim.id.qual]/4: the nested-name-specifier `::` designates the global namespace, so ::x is the
// global x that the block variable hides ([namespace.qual]/1)
int x = 4;
int main() { int x = 1; return ::x + x; }
