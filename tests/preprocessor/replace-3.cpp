// [cpp.replace.general]/3: valid redefinitions
#define OBJ_LIKE      (1-1)
#define OBJ_LIKE      /* whitespace */ (1-1) /* other */
#define FUNC_LIKE(a)   ( a )
#define FUNC_LIKE( a )(     /* note the whitespace */ \
                a /* other stuff on this line
                  */ )
OBJ_LIKE FUNC_LIKE(z)
