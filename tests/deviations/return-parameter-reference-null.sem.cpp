// expect: exit 3
// [expr.call]/7, [stmt.return]/6, [dcl.ref]/6: under the Itanium choice of the policy (a parameter of a class with a
// destructor that is not trivial is destroyed at the end of the full-expression containing the call, MODEL.md 14), the
// reference to the parameter the function returns designates it until then. GCC makes `return s;` return a reference
// to the null pointer value (catalogue entry return-parameter-reference-null); with `const S& q = s; return q;` it does not
// (param-reference-result-class.cpp).
struct S { int v; ~S() {} };
const S& self(S s) { return s; }
int main() { return self(S{3}).v; }
