// expect: exit 0
// [basic.indet]/2, [stmt.return]/2 (MODEL.md 9.1's S72 [I]): a return statement's operand initializes the call's result, so a
// function returning unsigned char returns an indeterminate value, which initializes or is assigned to an unsigned char object
unsigned char* p = new unsigned char;
unsigned char f() { return *p; }
unsigned char g() { unsigned char c = *p; return c; }
int main() { unsigned char d = f(); unsigned char e = g(); d = g(); (void)d; (void)e; delete p; return 0; }
