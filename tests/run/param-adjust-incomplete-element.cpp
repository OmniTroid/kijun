// expect: exit 0
// [dcl.array]/4, [dcl.fct]/5 (S93): an array of unknown bound of an incomplete class is a valid parameter type, adjusted
// to a pointer to the class, whose completeness the definition does not need
struct S;
void f(S a[]);
void f(S* a) { (void)a; }
int main() { f(nullptr); return 0; }
