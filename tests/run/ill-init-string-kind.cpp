// expect: ill-formed
// [dcl.init.string]/1: the literal must match the element type
int main() { char s[4] = u"ab"; return s[0]; }
