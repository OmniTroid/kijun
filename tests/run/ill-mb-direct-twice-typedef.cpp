// expect: ill-formed
// [class.mi]/3: a class is not a direct base class twice, by whatever name it is denoted
struct X { };
typedef X T;
struct Y : X, T { };
int main() { Y y; return 0; }
