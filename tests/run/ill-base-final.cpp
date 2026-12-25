// expect: ill-formed
// [class.pre]/6: a class marked final as a base class
struct F final { int f; }; struct D : F { int d; }; int main() { return 0; }
