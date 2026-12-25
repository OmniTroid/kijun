// expect: ill-formed
// [stmt.switch]/2: a converted constant expression of the scoped type
enum class E { a }; int main() { switch (E::a) { case 0: return 1; } return 0; }
