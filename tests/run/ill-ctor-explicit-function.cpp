// expect: ill-formed
// [dcl.fct.spec]/3: explicit in the declaration of a function that is not a constructor
struct S { explicit int f() { return 1; } }; int main() { return 0; }
