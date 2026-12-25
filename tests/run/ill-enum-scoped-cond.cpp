// expect: ill-formed
// [conv.general]/4: no contextual conversion to bool
enum class E { a }; int main() { if (E::a) return 1; return 0; }
