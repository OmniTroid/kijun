// expect: exit 1
// [except.ctor]/3: when z's initialization throws, the member g of the aggregate o, whose initialization
// completed, is destroyed: its destructor is invoked, which counts.
int n = 0;
struct T { int c; T(int c) : c(c) { if (c == 2) throw 1; } ~T() {} };
struct G { T a; ~G() { n++; } };
struct O { G g; T z; };
int main() { try { O o = { { T(1) }, T(2) }; } catch (int) { } return n; }
