// expect: ill-formed
// [dcl.init.list]/7: a constant that does not fit narrows
int main() { unsigned char c = {256}; return c; }
