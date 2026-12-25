// expect: ill-formed
// [class.static.data]/4: only a const integral or an inline static data member is initialized in its class
struct S { static int n = 5; }; int main() { return S::n; }
