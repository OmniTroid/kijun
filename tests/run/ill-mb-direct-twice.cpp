// expect: ill-formed
// [class.mi]/3: a class is not a direct base class twice
class X { };
class Y : public X, public X { };
int main() { Y y; return 0; }
