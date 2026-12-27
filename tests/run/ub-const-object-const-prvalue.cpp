// expect: undefined
// [dcl.type.cv]/4: a modification of the temporary materialized from a class prvalue of type const S ([expr.type]/2), modified in a const member function
struct S { int a; void f() const { const_cast<S*>(this)->a = 2; } };
typedef const S CS;
int main() { CS{1}.f(); return 0; }
