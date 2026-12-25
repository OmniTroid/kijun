// expect: ill-formed
// [class.static.data]/2: a local class has no static data member
int main() { struct L { static int n; }; return 0; }
