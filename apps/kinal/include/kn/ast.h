#pragma once
#include "kn/util.h"
#include "kn/source.h"

struct Expr;

typedef enum
{
    TY_VOID,
    TY_BOOL,
    TY_BYTE,
    TY_CHAR,
    TY_INT,
    TY_FLOAT,
    TY_F16,
    TY_F32,
    TY_F64,
    TY_F128,
    TY_I8,
    TY_I16,
    TY_I32,
    TY_I64,
    TY_U8,
    TY_U16,
    TY_U32,
    TY_U64,
    TY_ISIZE,
    TY_USIZE,
    TY_STRING,
    TY_ANY,
    TY_NULL,
    TY_PTR,
    TY_ARRAY,
    TY_PACKAGE,
    TY_CLASS,
    TY_STRUCT,
    TY_ENUM,
    TY_UNKNOWN
} TypeKind;

typedef struct Type Type;

struct Type
{
    TypeKind kind;
    TypeKind elem;
    int64_t array_len; // -1 for dynamic arrays
    int ptr_depth; // pointer depth for TY_PTR (0 for non-pointers)
    const char *name; // for class/struct/enum types
    struct Expr *array_len_expr; // unresolved constant-length expression from parser
    Type *sub; // array element, task result or callable result
    // Callable parameters use the same recursive type vector as Package.
    // 1 = declared signature, 2/3 = safe/unsafe function reference.
    int callable;
    int nullable;
    Type *package_elems; // element types for TY_PACKAGE
    int package_count;
    int package_cap;
};

static inline bool type_kind_has_name(TypeKind k)
{
    return k == TY_CLASS || k == TY_STRUCT || k == TY_ENUM;
}

static inline Type type_make(TypeKind k)
{
    Type t;
    t.kind = k;
    t.elem = TY_UNKNOWN;
    t.array_len = 0;
    t.array_len_expr = 0;
    t.ptr_depth = 0;
    t.name = 0;
    t.sub = 0;
    t.callable = 0;
    t.nullable = 0;
    t.package_elems = 0;
    t.package_count = 0;
    t.package_cap = 0;
    return t;
}

static inline Type type_ptr(TypeKind elem)
{
    Type t;
    t.kind = TY_PTR;
    t.elem = elem;
    t.array_len = 0;
    t.array_len_expr = 0;
    t.ptr_depth = 1;
    t.name = 0;
    t.sub = 0;
    t.callable = 0;
    t.nullable = 0;
    t.package_elems = 0;
    t.package_count = 0;
    t.package_cap = 0;
    return t;
}

static inline Type type_array(TypeKind elem, int64_t len)
{
    Type t;
    t.kind = TY_ARRAY;
    t.elem = elem;
    t.array_len = len;
    t.array_len_expr = 0;
    t.ptr_depth = 0;
    t.name = 0;
    t.sub = 0;
    t.callable = 0;
    t.nullable = 0;
    t.package_elems = 0;
    t.package_count = 0;
    t.package_cap = 0;
    return t;
}

static inline Type type_clone(Type src)
{
    Type out = src;
    out.sub = 0;
    if (src.sub)
    {
        Type *sub = (Type *)kn_malloc(sizeof(Type));
        if (sub)
        {
            *sub = type_clone(*src.sub);
            out.sub = sub;
        }
    }
    out.package_elems = 0;
    out.package_count = 0;
    out.package_cap = 0;
    if (src.package_elems && src.package_count > 0)
    {
        Type *items = (Type *)kn_malloc(sizeof(Type) * (size_t)src.package_count);
        if (items)
        {
            for (int i = 0; i < src.package_count; i++)
                items[i] = type_clone(src.package_elems[i]);
            out.package_elems = items;
            out.package_count = src.package_count;
            out.package_cap = src.package_count;
        }
    }
    return out;
}

static inline Type type_package_of(const Type *items, int count)
{
    Type t = type_make(TY_PACKAGE);
    if (!items || count <= 0)
        return t;
    t.package_elems = (Type *)kn_malloc(sizeof(Type) * (size_t)count);
    if (!t.package_elems)
        return t;
    for (int i = 0; i < count; i++)
        t.package_elems[i] = type_clone(items[i]);
    t.package_count = count;
    t.package_cap = count;
    return t;
}

static inline bool type_is_package_placeholder(Type t)
{
    return t.kind == TY_PACKAGE && t.package_count <= 0;
}

static inline void type_set_array_elem(Type *ty, Type elem)
{
    if (!ty || ty->kind != TY_ARRAY)
        return;
    ty->elem = elem.kind;
    ty->name = elem.name;
    ty->sub = 0;
    Type *sub = (Type *)kn_malloc(sizeof(Type));
    if (!sub)
        return;
    *sub = type_clone(elem);
    ty->sub = sub;
}

static inline Type type_array_of(Type elem, int64_t len)
{
    Type t = type_array(elem.kind, len);
    t.name = elem.name;
    type_set_array_elem(&t, elem);
    return t;
}

static inline Type type_immediate_elem(Type t)
{
    if (t.kind == TY_PTR && t.ptr_depth > 1)
    {
        Type e = type_ptr(t.elem);
        e.ptr_depth = t.ptr_depth - 1;
        e.name = t.name;
        return e;
    }
    if (t.kind == TY_ARRAY && t.sub)
        return type_clone(*t.sub);
    Type e = type_make(t.elem);
    e.name = t.name;
    return e;
}

static inline bool type_is_array(Type t)
{
    return t.kind == TY_ARRAY;
}

static inline Type type_class(const char *name)
{
    Type t;
    t.kind = TY_CLASS;
    t.elem = TY_UNKNOWN;
    t.array_len = 0;
    t.array_len_expr = 0;
    t.ptr_depth = 0;
    t.name = name;
    t.sub = 0;
    t.callable = 0;
    t.nullable = 0;
    t.package_elems = 0;
    t.package_count = 0;
    t.package_cap = 0;
    return t;
}

static inline Type type_task_of(Type result)
{
    Type task = type_class("IO.Async.Task");
    task.sub = (Type *)kn_malloc(sizeof(Type));
    if (!task.sub) kn_die("out of memory");
    *task.sub = result;
    return task;
}

static inline Type type_struct(const char *name)
{
    Type t;
    t.kind = TY_STRUCT;
    t.elem = TY_UNKNOWN;
    t.array_len = 0;
    t.array_len_expr = 0;
    t.ptr_depth = 0;
    t.name = name;
    t.sub = 0;
    t.callable = 0;
    t.nullable = 0;
    t.package_elems = 0;
    t.package_count = 0;
    t.package_cap = 0;
    return t;
}

static inline Type type_enum(const char *name)
{
    Type t;
    t.kind = TY_ENUM;
    t.elem = TY_UNKNOWN;
    t.array_len = 0;
    t.array_len_expr = 0;
    t.ptr_depth = 0;
    t.name = name;
    t.sub = 0;
    t.callable = 0;
    t.nullable = 0;
    t.package_elems = 0;
    t.package_count = 0;
    t.package_cap = 0;
    return t;
}

typedef enum
{
    ACC_PUBLIC,
    ACC_PRIVATE,
    ACC_PROTECTED,
    ACC_INTERNAL
} Access;

typedef enum
{
    SAFETY_SAFE,
    SAFETY_TRUSTED,
    SAFETY_UNSAFE
} Safety;

typedef enum
{
    EXPR_INT,
    EXPR_FLOAT,
    EXPR_BOOL,
    EXPR_CHAR,
    EXPR_DEFAULT,
    EXPR_NULL,
    EXPR_STRING,
    EXPR_VAR,
    EXPR_CALL,
    EXPR_MEMBER_CALL,
    EXPR_BINARY,
    EXPR_UNARY,
    EXPR_ARRAY,
    EXPR_PACKAGE,
    EXPR_DICT,
    EXPR_ASSIGN,
    EXPR_MEMBER,
    EXPR_INDEX,
    EXPR_IF,
    EXPR_SWITCH,
    EXPR_IS,
    EXPR_THIS,
    EXPR_BASE,
    EXPR_NEW,
    EXPR_CAST,
    EXPR_FUNC_REF,
    EXPR_INVOKE,
    EXPR_ANON_FUNC,
    EXPR_BLOCK_LITERAL,
    EXPR_AWAIT,
    EXPR_CHARACTERS
} ExprKind;

typedef struct Expr Expr;
typedef struct Stmt Stmt;
typedef struct Param Param;
typedef struct ExprSwitchCase ExprSwitchCase;
typedef struct StmtSwitchCase StmtSwitchCase;

typedef struct
{
    Expr **items;
    int count;
    int cap;
    // Present only on reordered calls. Maps each evaluation step to its ABI slot.
    int *evaluation_order;
    const char *inferred_template;
} ExprList;

static inline int kn_argument_slot(const ExprList *args, int step)
{
    return args->evaluation_order ? args->evaluation_order[step] : step;
}

struct ExprSwitchCase
{
    Expr *match;
    Expr *body;
    int is_default;
    int line;
    int col;
};

typedef struct
{
    ExprSwitchCase *items;
    int count;
    int cap;
} ExprSwitchCaseList;

typedef struct
{
    const char **items;
    int count;
    int cap;
} NameList;

typedef struct
{
    Type *items;
    int count;
    int cap;
} TypeList;

typedef struct
{
    const char *name;
    int ip;
    int nested_depth;
} BlockRecord;

typedef struct
{
    BlockRecord *items;
    int count;
    int cap;
} BlockRecordList;

typedef struct
{
    const char *name;
    const char *resolved_name;
    ExprList args;
} Attribute;

typedef struct
{
    Attribute *items;
    int count;
    int cap;
} AttrList;

// Backend-independent call resolution produced after semantic analysis. This
// is the first Typed HIR slice: backends consume this record instead of
// re-interpreting the parser-facing call fields to decide what is being called.
typedef enum
{
    KN_CALL_TARGET_UNRESOLVED = 0,
    KN_CALL_TARGET_BUILTIN,
    KN_CALL_TARGET_FUNCTION,
    KN_CALL_TARGET_DELEGATE_KINAL,
    KN_CALL_TARGET_DELEGATE_C,
    KN_CALL_TARGET_STATIC_METHOD,
    KN_CALL_TARGET_DIRECT_METHOD,
    KN_CALL_TARGET_VIRTUAL_METHOD,
    KN_CALL_TARGET_INTERFACE_METHOD
} KnCallTargetKind;

typedef struct
{
    KnCallTargetKind kind;
    int builtin_id;
    const char *symbol;
    const char *owner;
    int method_index;
    int has_receiver;
} KnResolvedCall;

// Backend-independent binary lowering plan produced by semantic analysis.
// Native and KNC consume this record as their semantic dispatch boundary.
typedef enum
{
    KN_BINARY_LOWER_UNRESOLVED = 0,
    KN_BINARY_LOWER_NUMERIC_ARITHMETIC,
    KN_BINARY_LOWER_STRING_CONCAT,
    KN_BINARY_LOWER_POINTER_ARITHMETIC,
    KN_BINARY_LOWER_BITWISE,
    KN_BINARY_LOWER_STRING_EQUALITY,
    KN_BINARY_LOWER_REFERENCE_EQUALITY,
    KN_BINARY_LOWER_SCALAR_EQUALITY,
    KN_BINARY_LOWER_NUMERIC_COMPARISON,
    KN_BINARY_LOWER_LOGICAL_SHORT_CIRCUIT
} KnBinaryLoweringKind;

typedef enum
{
    KN_BINARY_POINTER_NONE = 0,
    KN_BINARY_POINTER_LHS,
    KN_BINARY_POINTER_RHS
} KnBinaryPointerSide;

typedef struct
{
    KnBinaryLoweringKind kind;
    Type lhs_coercion;
    Type rhs_coercion;
    KnBinaryPointerSide pointer_side;
    int is_unsigned;
    int integer_bits;
} KnResolvedBinary;

struct Expr
{
    ExprKind kind;
    int line;
    int col;
    Type type; // resolved by sema
    int requires_non_null;
    int null_safe;
    int coalesce;
    int is_expansion; // contextual Expand on a call argument
    int foreach_length;
    unsigned character_prefix : 1;
    unsigned addressed : 1;
    unsigned late_global : 1;
    unsigned borrow_bytes : 1;
    int typed_default; // default(Type) is a value, never an omitted argument
    int unit_global; // resolved explicitly in the Unit scope, even if a local or field shadows it
    TypeKind implicit_unbox; // TY_VOID unless a contextual scalar conversion checks an any tag
    Type async_result_type; // hidden awaited result type for Task-like expressions
    KnResolvedCall resolved_call; // meaningful for EXPR_CALL and EXPR_MEMBER_CALL after sema
    KnResolvedBinary resolved_binary; // meaningful for EXPR_BINARY after sema
    union
    {
        int64_t int_val;
        double float_val;
        struct { const char *ptr; int len; } str_val;
        struct { const char *name; Expr *constant; } var;
        struct { const char *name; ExprList args; NameList arg_names; int builtin_id; TypeList type_args; } call;
        struct { Expr *recv; const char *name; ExprList args; NameList arg_names; int builtin_id; TypeList type_args; int is_static; const char *static_type; int method_index; const char *method_owner; int is_qual_call; const char *qual_name; int is_property_compound; int bound_index_receiver; } member_call;
        struct { Expr *callee; ExprList args; NameList arg_names; } invoke;
        struct { int op; Expr *left; Expr *right; } binary;
        struct { int op; Expr *expr; int is_postfix; Expr *property_setter; } unary;
        struct { ExprList items; int variadic_pack; int has_expansion; } array;
        struct { ExprList items; } package;
        struct { ExprList keys; ExprList values; } dict;
        struct { Expr *target; Expr *value; int is_compound; } assign;
        struct { Expr *cond; Expr *then_expr; Expr *else_expr; } if_expr;
        struct { Expr *value; ExprSwitchCaseList cases; } switch_expr;
        struct { Expr *expr; Type target; } is_expr;
        struct { Expr *recv; const char *name; int is_static; const char *static_type; int field_index; const char *field_owner; int is_enum_const; int64_t enum_value; const char *enum_type; } member;
        struct { Expr *recv; Expr *index; int package_index; int foreach_item; } index;
        struct { const char *class_name; ExprList args; NameList arg_names; int ctor_index; Type *array_element; } new_expr;
        struct { Type type; Expr *expr; int custom_method_index; const char *custom_method_owner; } cast;
        struct { Expr *expr; } await_expr;
        struct { const char *qname; int builtin_id; TypeList type_args; } func_ref;
        struct { Type ret_type; Param *params; int param_count; int param_cap; Stmt *body; Safety safety; const char *debug_name; const char *qname; int id; } anon_func;
        struct { Safety safety; Stmt *body; BlockRecordList records; const char *debug_name; int id; } block_lit;
    } v;
};

typedef enum
{
    ST_BLOCK,
    ST_VAR,
    ST_ASSIGN,
    ST_EXPR,
    ST_IF,
    ST_SWITCH,
    ST_WHILE,
    ST_FOR,
    ST_RETURN,
    ST_BREAK,
    ST_CONTINUE,
    ST_TRY,
    ST_THROW,
    ST_BLOCK_RECORD,
    ST_BLOCK_JUMP
} StmtKind;

typedef struct
{
    Stmt **items;
    int count;
    int cap;
} StmtList;

struct StmtSwitchCase
{
    Expr *match;
    Stmt *body;
    int is_default;
    int line;
    int col;
};

typedef struct
{
    StmtSwitchCase *items;
    int count;
    int cap;
} StmtSwitchCaseList;

	struct Stmt
	{
	    StmtKind kind;
	    int line;
	    int col;
	    union
	    {
	        struct { StmtList stmts; } block;
	        // `name_line/name_col` points at the identifier token for better diagnostics (e.g. unused variable).
	        struct { Type type; const char *name; int name_line; int name_col; NameList package_fields; Expr *init; int is_const; const KnSource *src; const char *unit; } var;
	        struct { const char *name; Expr *value; } assign;
	        struct { Expr *expr; } expr;
        struct { Expr *cond; Stmt *then_s; Stmt *else_s; const char *pattern_name; int pattern_line; int pattern_col; int is_const; int const_value; } ifs;
            struct { Expr *value; StmtSwitchCaseList cases; } switchs;
	        struct { Expr *cond; Stmt *body; } whiles;
	        struct { Stmt *init; Expr *cond; Expr *post; Stmt *body; } fors;
        struct { Expr *expr; } ret;
        struct { Stmt *try_block; Stmt *catch_block; Type catch_type; const char *catch_name; int has_param; } trys;
        struct { Expr *expr; } throws;
        struct { const char *name; int ip; int nested_depth; } record;
        struct { Expr *target; } jump;
    } v;
};

struct Param
{
    const char *name;
    Type type;
    Expr *default_value;
    const KnSource *src;
    int line;
    int col;
    int materialized_default;
};

typedef struct
{
    Param *items;
    int count;
    int cap;
} ParamList;

typedef struct
{
    const char *name;
    Type ret_type;
    ParamList params;
    const char **type_params;
    Type *type_constraints;
    int type_param_count;
    int type_param_cap;
    Stmt *body;
    Safety safety;
    AttrList attrs;
    const KnSource *src;
    int is_extern;
    int extern_abi;
    const char *extern_symbol;
    int is_delegate;
    int delegate_abi;
    const char *delegate_symbol_name;
    const char *symbol_name;
    int is_overload;
    int is_variadic;
    int is_static;
    int is_async;
    Type async_result_type;
    int is_generic_instance;
    const char *generic_template_qname;
    Type *generic_args;
    int generic_arg_count;
    const char *unit;
    const char *qname;
    int line;
    int col;
} Func;

enum
{
    KN_EXTERN_ABI_C = 0,
    KN_EXTERN_ABI_SYSTEM = 1
};

enum
{
    KN_DELEGATE_ABI_KINAL = 0,
    KN_DELEGATE_ABI_C = 1
};

typedef struct
{
    Func *items;
    int count;
    int cap;
} FuncList;

typedef enum
{
    IMPORT_OPEN,
    IMPORT_ALIAS,
    IMPORT_SYMBOL,
    IMPORT_LOCAL_ALIAS
} ImportKind;

typedef struct
{
    int kind; // ImportKind
    const char *module;
    const char *local;
    const char *remote;
    const char *unit;
    int global; // for IMPORT_SYMBOL: 1 means callable as global symbol alias
    int line;
    int col;
} ImportMap;

typedef struct
{
    ImportMap *items;
    int count;
    int cap;
} ImportList;

typedef struct
{
    const char *name;
    Type type;
    Expr *init;
    Access access;
    int is_static;
    AttrList attrs;
    const KnSource *src;
    int line;
    int col;
    int name_line;
    int name_col;
} Field;

typedef struct
{
    Field *items;
    int count;
    int cap;
} FieldList;

typedef struct
{
    const char *name;
    Type ret_type;
    ParamList params;
    Stmt *body;
    Safety safety;
    Access access;
    int is_static;
    int is_virtual;
    int is_override;
    int is_abstract;
    int is_sealed;
    int is_constructor;
    int is_async;
    const char *symbol_name;
    int is_variadic;
    int is_overload;
    Type async_result_type;
    AttrList attrs;
    const KnSource *src;
    int line;
    int col;
} Method;

typedef struct
{
    Method *items;
    int count;
    int cap;
} MethodList;

typedef struct
{
    const char *name;
    const char *qname;
    const char *owner_type_qname;
    const char *base;
    const char **interfaces;
    int interface_count;
    AttrList attrs;
    FieldList fields;
    MethodList methods;
    int is_static_class;
    int is_abstract;
    int is_sealed;
    const KnSource *src;
    int line;
    int col;
    const char *unit;
} ClassDecl;

typedef struct
{
    ClassDecl *items;
    int count;
    int cap;
} ClassList;

typedef struct
{
    const char *name;
    const char *qname;
    const char *owner_type_qname;
    AttrList attrs;
    MethodList methods;
    const KnSource *src;
    int line;
    int col;
    const char *unit;
} InterfaceDecl;

typedef struct
{
    InterfaceDecl *items;
    int count;
    int cap;
} InterfaceList;

typedef struct
{
    const char *name;
    int64_t value;
    const KnSource *src;
    int line;
    int col;
} EnumItem;

typedef struct
{
    EnumItem *items;
    int count;
    int cap;
} EnumItemList;

typedef struct
{
    const char *name;
    const char *qname;
    const char *owner_type_qname;
    Type underlying;
    AttrList attrs;
    EnumItemList items;
    const KnSource *src;
    int line;
    int col;
    const char *unit;
} EnumDecl;

typedef struct
{
    EnumDecl *items;
    int count;
    int cap;
} EnumList;

typedef struct
{
    const char *name;
    const char *qname;
    const char *owner_type_qname;
    AttrList attrs;
    FieldList fields;
    int is_packed;
    int align; // 0 means default
    const KnSource *src;
    int line;
    int col;
    const char *unit;
} StructDecl;

typedef struct
{
    StructDecl *items;
    int count;
    int cap;
} StructList;

enum
{
    KN_META_TARGET_NONE = 0,
    KN_META_TARGET_FUNCTION = 1 << 0,
    KN_META_TARGET_EXTERN_FUNCTION = 1 << 1,
    KN_META_TARGET_DELEGATE_FUNCTION = 1 << 2,
    KN_META_TARGET_CLASS = 1 << 3,
    KN_META_TARGET_STRUCT = 1 << 4,
    KN_META_TARGET_ENUM = 1 << 5,
    KN_META_TARGET_INTERFACE = 1 << 6,
    KN_META_TARGET_METHOD = 1 << 7,
    KN_META_TARGET_FIELD = 1 << 8
};

enum
{
    KN_META_KEEP_NONE = 0,
    KN_META_KEEP_SOURCE = 1,
    KN_META_KEEP_COMPILE = 2,
    KN_META_KEEP_RUNTIME = 3
};

enum
{
    KN_META_OWNER_NONE = 0,
    KN_META_OWNER_FUNCTION = 1,
    KN_META_OWNER_CLASS = 2,
    KN_META_OWNER_STRUCT = 3,
    KN_META_OWNER_ENUM = 4,
    KN_META_OWNER_INTERFACE = 5,
    KN_META_OWNER_METHOD = 6,
    KN_META_OWNER_FIELD = 7
};

typedef struct
{
    const char *name;
    const char *qname;
    ParamList params;
    uint32_t target_mask;
    int keep_kind;
    int repeatable;
    const KnSource *src;
    int line;
    int col;
    const char *unit;
} MetaDecl;

// Compile-time obligations for instantiated nominal types and methods.
typedef struct KnTemplateBound {
    const KnSource *definition, *caller;
    const char *declaration_unit, *caller_unit;
    Type argument, required;
    int line, col;
    struct KnTemplateBound *next;
} KnTemplateBound;

typedef struct
{
    MetaDecl *items;
    int count;
    int cap;
    KnTemplateBound *bounds;
    struct KnTemplateBatch *templates;
    NameList addressed_names;
} MetaList;

Expr *new_expr(ExprKind kind, int line, int col);
Stmt *new_stmt(StmtKind kind, int line, int col);
void exprlist_push(ExprList *list, Expr *e);
void exprswitchcaselist_push(ExprSwitchCaseList *list, ExprSwitchCase c);
void namelist_push(NameList *list, const char *name);
void typelist_push(TypeList *list, Type t);
void blockrecordlist_push(BlockRecordList *list, BlockRecord r);
void stmtlist_push(StmtList *list, Stmt *s);
void stmtswitchcaselist_push(StmtSwitchCaseList *list, StmtSwitchCase c);
void attrlist_push(AttrList *list, Attribute a);
void paramlist_push(ParamList *list, Param p);
void funclist_push(FuncList *list, Func f);
bool func_matches_entry(const Func *f, const char *entry);
void importlist_push(ImportList *list, ImportMap m);
void fieldlist_push(FieldList *list, Field f);
void methodlist_push(MethodList *list, Method m);
void classlist_push(ClassList *list, ClassDecl c);
void interfacelist_push(InterfaceList *list, InterfaceDecl i);
void enumitemlist_push(EnumItemList *list, EnumItem it);
void enumlist_push(EnumList *list, EnumDecl e);
void structlist_push(StructList *list, StructDecl s);
void metalist_push(MetaList *list, MetaDecl m);
