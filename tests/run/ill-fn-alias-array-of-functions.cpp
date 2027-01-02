// expect: ill-formed: line 4: the element type of an array shall not be a function type ([dcl.array]/4)
// [dcl.array]/4 (S93): an array of a function type named by a typedef-name
typedef int F(int);
F a[2];
int main() { return 0; }
