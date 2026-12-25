// expect: ill-formed
// [dcl.type.simple]/1, [dcl.typedef]: a variable's name is not a type-name
int V = 1;
int main() { V x = 0; return x; }
