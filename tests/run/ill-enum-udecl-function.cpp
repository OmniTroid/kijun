// expect: ill-formed
// [enum.udecl]/1, [basic.lookup.general]/4: type-only lookup finds no type, only a function
void E();
using enum E;
int main() {}
