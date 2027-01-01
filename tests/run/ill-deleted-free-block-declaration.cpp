// expect: ill-formed: line 4: the function 'f' is deleted
// [dcl.fct.def.delete]/2: a block-scope declaration redeclares the deleted function, which a call through it selects (S86)
void f(int) = delete;
int main() { void f(int); f(1); }
