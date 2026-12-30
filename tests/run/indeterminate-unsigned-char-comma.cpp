// expect: exit 0
// [basic.indet]/2: the right operand of a comma carries the indeterminate value
int main() { unsigned char* p = new unsigned char; unsigned char d = (0, *p); unsigned char f = (1, (unsigned char)*p); d = (2, *p);
  (void)d; (void)f; delete p; return 0; }
