// expect: ill-formed
// [dcl.enum]/5, [expr.const.core]/2: an enumerator's value whose class temporary has a user-provided destructor
struct T { int v; ~T() {} };
enum E { a = T{5}.v };
int main() { return a; }
