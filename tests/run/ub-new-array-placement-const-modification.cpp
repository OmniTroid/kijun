// expect: undefined
// [basic.life]/10, [dcl.type.cv]/4 (S66): the name of the array of int designates the array of const int an array placement
// new-expression created in its storage, and assigning to its element modifies a const object
#include <new>
int main() { int buf[2] = {1, 2}; new (buf) const int[2]{3, 4}; buf[0] = 1; return buf[0]; }
