// expect: exit 35
// [dcl.meaning.general]/8: parentheses around a declarator without a ptr-operator do not change
// its type; array bounds after them bind first ([dcl.array]/3)
typedef int T;
int main() { { T (a[2])[3] = {{1, 2, 3}, {4, 5, 6}}; T ((b)) = 7; return a[1][0] + b + sizeof(a); } }
