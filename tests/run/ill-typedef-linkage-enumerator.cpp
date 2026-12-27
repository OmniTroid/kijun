// expect: ill-formed
// [basic.scope.scope]/6: an enumerator of an unnamed enumeration defined in a typedef declaration, bound in the
// enclosing scope ([dcl.enum]/12), and a variable of its name
typedef enum { a } E;
int a;
int main() { return 0; }
