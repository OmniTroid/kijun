// expect: ill-formed
// [class.nest]/1 (example): a nested class is not found outside its class unqualified
struct enclose { struct inner { int i; }; }; inner* p = 0; int main() { return 0; }
