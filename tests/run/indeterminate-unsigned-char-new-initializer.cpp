// expect: exit 0
// [basic.indet]/2: the object a new-expression creates, of unsigned char type, initialized from an indeterminate value
int main() { unsigned char* p = new unsigned char; unsigned char* q = new unsigned char(*p); unsigned char* r = new unsigned char{*q};
  delete r; delete q; delete p; return 0; }
