// expect: ill-formed
// [dcl.type.cv]/1, [expr.pre.incr]/1: a block-scope type alias of `const int`; its variable cannot be modified
int main() { typedef const int CI; CI x = 1; ++x; return 0; }
