// expect: exit 2
// [class.member.lookup]/2, /5: in the declaration set, type declarations are replaced by the types
// they designate, so P::U and Q::U, both `long`, are one declaration set and `U` is unambiguous
struct P { typedef long U; };
struct Q { typedef long U; };
struct R : P, Q { U u; };
int main() { R r; r.u = 2; return r.u; }
