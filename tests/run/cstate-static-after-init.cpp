// expect: exit 75
// [basic.life]/2: an object with static storage duration initialized by its constructor is within its
// lifetime once that returns, so the dynamic initialization of `y`, after it, may call its member
// functions; one constant-initialized is within its lifetime from the start (MODEL.md 9.1)
struct S { int v; S() : v(7) {} int get() { return v; } };
struct T { int w; int get() { return w; } };
int use();
int useT();
S s;
int y = use();
int z = useT();
T t = {5};
int use() { return s.get(); }
int useT() { return t.get(); }
int main() { return y * 10 + z; }
