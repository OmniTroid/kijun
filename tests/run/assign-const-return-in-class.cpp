// expect: exit 0
// [dcl.fct]/1, [class.copy.assign]: a user-provided assignment operator whose return type is const-qualified, defined in
// its class (before S51 the C++ tool called it ill-formed, "the definition of 'operator=' does not match its
// declaration": the body's return type lost its const)
struct S { int v; const S operator=(const S& o) { v = o.v; return *this; } };
int main() { S a{1}, b{2}; a = b; return a.v - 2; }
