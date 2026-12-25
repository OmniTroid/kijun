// expect: ill-formed
// [class.dtor]/1: the name after ~ names the class
struct S { ~T() {} }; int main() { return 0; }
