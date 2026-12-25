// expect: ill-formed
// [dcl.init.string]/2
int main() { char s[3] = "abc"; return s[0]; }
