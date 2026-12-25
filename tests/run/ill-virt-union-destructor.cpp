// expect: ill-formed
// [class.union.general]/4: nor a virtual destructor
union U { virtual ~U() {} int x; };
int main() { return 0; }
