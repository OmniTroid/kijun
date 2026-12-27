// expect: ill-formed
// [dcl.inline]/4, [basic.def.odr]/2: an inline declaration of a variable after its definition, itself a definition
int v = 4;
inline int v;
int main() { return v; }
