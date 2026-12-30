// expect: exit 0
// [basic.indet]/2: the exception object of unsigned char type is copy-initialized from the indeterminate value
// ([except.throw]/3), and initializes the handler's variable ([except.handle]/15)
int main() { unsigned char* p = new unsigned char; int r = 1;
  try { throw *p; } catch (unsigned char x) { unsigned char y = x; (void)y; r = 0; } delete p; return r; }
