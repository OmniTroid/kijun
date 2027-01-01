// expect: ill-formed: line 4: redefinition of 'f'
// [basic.def.odr]/1: two deleted definitions of one function (S86)
void f(int) = delete;
void f(int) = delete;
int main() { return 0; }
