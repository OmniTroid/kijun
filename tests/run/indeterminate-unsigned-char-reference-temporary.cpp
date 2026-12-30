// expect: exit 0
// [basic.indet]/2, [conv.rval]: the temporary a reference to const unsigned char binds is initialized by the call's
// indeterminate value
unsigned char* p = new unsigned char;
unsigned char f() { return *p; }
int main() { const unsigned char& r = f(); (void)r; delete p; return 0; }
