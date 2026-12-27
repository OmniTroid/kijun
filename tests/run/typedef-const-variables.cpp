// expect: exit 32
// [dcl.type.cv]/1, [dcl.typedef]/1, /2: type aliases of const-qualified types, declared by typedef
// declarations and alias-declarations at namespace, block and class scope, in namespaces and classes named
// by qualified names; their variables are const; redundant cv-qualifications through them are ignored
// (`const CI`, `CI const`, `typedef const CI CCI;`); redeclarations of the same type
typedef const int CI;
using CI2 = const int;
typedef CI CI3;
typedef const CI CCI;
typedef CI const CCI2;
typedef const int CI;
typedef CI CI;
enum E { e0, e1, e2 };
typedef const E CE;
typedef int* const CP;
typedef int* P;
typedef const P CQ;
namespace N { typedef const int NI; using NJ = const int; }
struct S { typedef const int M; using K = const long; static const int k = 1; };
int g = 5;
CI a = 1;
CI2 b = 2;
const CI c = 3;
CI const d = 4;
CCI e = 5;
CCI2 f = 6;
CE en = e2;
CP p = &g;
CQ q = &g;
N::NI ni = 3;
N::NJ nj = 1;
S::M sm = 2;
S::K sk = 1;
int main() {
  typedef const int L;
  using L2 = const int;
  L l = 1;
  L2 l2 = 1;
  CI3 x = 0;
  *p = 1;     // the pointer is const, not what it points to
  *q += 1;
  return a + b + c + d + e + f + en + g + ni + nj + sm + sk + l + l2 + x + S::k - 3;
}
