// expect: ill-formed
// [expr.const.core]/2 in an enumerator value ([dcl.enum]/5)
enum E { A = (int)(3e38f * 2 > 0) }; int main() { return A; }
