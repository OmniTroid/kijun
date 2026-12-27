// expect: ill-formed
// [stmt.label]/2, [expr.const.core]/2: a case label whose class temporary has a user-provided destructor
struct T { int v; ~T() {} };
int main() { switch (1) { case T{1}.v: return 1; } return 0; }
