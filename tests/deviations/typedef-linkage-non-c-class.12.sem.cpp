// expect: ill-formed
// [dcl.typedef]/5: recursively: a member class defined outside the class with a member function
typedef struct { struct In; int a; } T;
struct T::In { int f() { return 1; } };
int main() { T::In i; return i.f() - 1; }
