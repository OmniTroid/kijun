// expect: ill-formed: line 3: the element type of an array shall not be cv void ([dcl.array]/4)
// [dcl.array]/4 (S93): the array type of a parameter's declarator is checked before the adjustment
void f(void a[]);
int main() { return 0; }
