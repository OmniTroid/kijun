// expect: ill-formed
// [class.static.data]/2: a class nested in a local class is local and has no static data member
int main() { struct L { struct N { static int s; }; }; return 0; }
