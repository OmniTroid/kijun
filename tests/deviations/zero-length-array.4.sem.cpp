// expect: ill-formed
// [dcl.array]/1 (S64): the bound of the parenthesized nofun-type-id's array type is greater than zero, unlike the
// noptr-new-declarator's expression ([expr.new]/6)
int main() { int* p = new (int[0]); delete[] p; return 0; }
