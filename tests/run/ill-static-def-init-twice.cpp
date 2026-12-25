// expect: ill-formed
// [class.static.data]/4: a const static data member initialized in its class is defined without an initializer
struct S { static const int k = 1; }; const int S::k = 1; int main() { return S::k; }
