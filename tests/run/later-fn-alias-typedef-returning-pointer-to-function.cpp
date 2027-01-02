// expect: not in the reference yet: line 4: a function returning a pointer or reference to a function is not in the reference yet
// [dcl.typedef]/1 (S93): a typedef of a function type returning a pointer to function, declared by a parenthesized
// function declarator
typedef int (*PF(int))(int);
int main() { return 0; }
