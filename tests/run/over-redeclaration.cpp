// expect: exit 6
// [dcl.fct]/4, [basic.scope.scope]/4 (example): top-level const of a parameter and a typedef-name do
// not change the parameter-type-list, so these declare and define one function; an enumeration is
// another type, so f(E) is another overload
typedef int Int;
enum E : int { a };
int f(const int);
int f(Int x) { return x; }
int f(E) { return 5; }
int main() { return f(1) + f(a); }
