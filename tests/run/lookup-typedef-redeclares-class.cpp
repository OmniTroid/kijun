// expect: exit 2
// [basic.scope.scope]/4, /6: a typedef-name declared after a class of the same name in the same
// scope corresponds to it but names the same type, so it does not conflict
struct S { int v = 2; };
typedef S S;
typedef struct S S;
int main() { S s; return s.v; }
