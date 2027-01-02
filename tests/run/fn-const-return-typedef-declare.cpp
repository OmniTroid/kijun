// expect: exit 3
// [dcl.fct]/1, /19 (S93): a typedef of a function type with a const-qualified return type declares a function that a
// spelled definition defines, and a pointer to it
typedef const int CF(int);
CF f;
const int f(int x) { return x + 1; }
CF* p = f;
int main() { return p(2); }
