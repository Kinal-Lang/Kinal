// Internal sema fragment: type validation, lookup, and declaration checks

static bool eval_const_expr_impl(Sema *s, Expr *e, int64_t *out);
static bool eval_const_expr_scoped_impl(Sema *s, Expr *e, int64_t *out);
static NameList clone_namelist(const NameList *src);

// Declaration types are checked before runtime global initialization. Bounds
// may still refer to Const declarations in their unit; local bindings take
// precedence, and ordinary expressions do not gain forward-global visibility.
static Stmt *array_bound_constant(Sema *s, const char *name)
{
    if (!s || !s->array_length_depth || !s->globals || !name) return 0;
    const char *unit = s->current_unit ? s->current_unit : "";
    for (int i = 0; i < s->globals->count; ++i)
    {
        Stmt *global = s->globals->items[i];
        if (!global || global->kind != ST_VAR || !global->v.var.is_const || !global->v.var.init)
            continue;
        const char *decl_unit = global->v.var.unit ? global->v.var.unit : "";
        if (kn_strcmp(unit, decl_unit) == 0 && kn_strcmp(name, global->v.var.name) == 0)
            return global;
    }
    return 0;
}

static bool eval_const_expr_scoped(Sema *s, Expr *e, int64_t *out)
{
    if (!e || !out) return false;
    if (!sema_enter_const_eval(s, e))
        return false;
    bool ok = eval_const_expr_scoped_impl(s, e, out);
    sema_leave_const_eval(s);
    return ok;
}

static bool eval_const_expr_scoped_impl(Sema *s, Expr *e, int64_t *out)
{
    if (!e || !out) return false;
    switch (e->kind)
    {
    case EXPR_VAR:
    {
        VarSym *v = scope_find(s ? s->scope : 0, e->v.var.name);
        if (!v)
        {
            Stmt *global = array_bound_constant(s, e->v.var.name);
            return global && eval_const_expr_scoped(s, global->v.var.init, out);
        }
        if (!v || !v->is_const || !v->origin)
            return false;
        return eval_const_expr_scoped(s, v->origin, out);
    }
    case EXPR_UNARY:
    {
        int64_t v = 0;
        if (!eval_const_expr_scoped(s, e->v.unary.expr, &v)) return false;
        if (e->v.unary.op == TOK_MINUS) { *out = -v; return true; }
        if (e->v.unary.op == TOK_NOT) { *out = !v; return true; }
        return false;
    }
    case EXPR_BINARY:
    {
        int64_t l = 0, r = 0;
        if (!eval_const_expr_scoped(s, e->v.binary.left, &l)) return false;
        if (!eval_const_expr_scoped(s, e->v.binary.right, &r)) return false;
        switch ((TokenType)e->v.binary.op)
        {
        case TOK_PLUS: *out = l + r; return true;
        case TOK_MINUS: *out = l - r; return true;
        case TOK_STAR: *out = l * r; return true;
        case TOK_SLASH: if (r == 0) return false; *out = l / r; return true;
        case TOK_PERCENT: if (r == 0) return false; *out = l % r; return true;
        case TOK_EQ: *out = (l == r); return true;
        case TOK_NE: *out = (l != r); return true;
        case TOK_LT: *out = (l < r); return true;
        case TOK_LE: *out = (l <= r); return true;
        case TOK_GT: *out = (l > r); return true;
        case TOK_GE: *out = (l >= r); return true;
        case TOK_ANDAND: *out = (l && r); return true;
        case TOK_OROR: *out = (l || r); return true;
        case TOK_AMP: *out = (l & r); return true;
        case TOK_BITOR: *out = (l | r); return true;
        case TOK_XOR: *out = (l ^ r); return true;
        case TOK_SHL: *out = (l << r); return true;
        case TOK_SHR: *out = (l >> r); return true;
        default: return false;
        }
    }
    default:
        return eval_const_expr(s, e, out);
    }
}

static void resolve_array_len_expr(Sema *s, Type *t, int line, int col)
{
    if (!s || !t || t->kind != TY_ARRAY || t->array_len >= 0 || !t->array_len_expr)
        return;

    s->array_length_depth++;
    Type it = sema_expr_with_expected(s, t->array_len_expr, type_make(TY_INT), "Array length requires integer type");
    int64_t len = 0;
    bool constant = is_integer_kind(it.kind) && eval_const_expr_scoped(s, t->array_len_expr, &len);
    s->array_length_depth--;
    if (!is_integer_kind(it.kind))
    {
        sema_error(s, line, col, 1, "Array Length", "Array length must be an integer constant expression");
        t->array_len_expr = 0;
        return;
    }

    if (!constant)
    {
        sema_error(s, line, col, 1, "Array Length", "Array length must be a constant integer expression");
        t->array_len_expr = 0;
        return;
    }

    if (len < 0)
        sema_error(s, line, col, 1, "Array Length", "Array length cannot be negative");
    else
        t->array_len = len;
    t->array_len_expr = 0;
}

static void validate_type_ref(Sema *s, Type *t, int line, int col, int allow_void)
{
    if (t && t->callable && t->sub)
    {
        validate_type_ref(s, t->sub, line, col, 1);
        for (int i = 0; i < t->package_count; ++i)
            validate_type_ref(s, &t->package_elems[i], line, col, 0);
        return;
    }
    int hidden_class_alias = (t && t->kind == TY_CLASS && t->name && qname_uses_hidden_module_alias(s, t->name));
    int hidden_struct_alias = (t && t->kind == TY_STRUCT && t->name && qname_uses_hidden_module_alias(s, t->name));
    int hidden_enum_alias = (t && t->kind == TY_ENUM && t->name && qname_uses_hidden_module_alias(s, t->name));
    int hidden_ptr_class_alias = (t && (t->kind == TY_PTR || t->kind == TY_ARRAY) && t->elem == TY_CLASS &&
                                  t->name && qname_uses_hidden_module_alias(s, t->name));
    int hidden_ptr_struct_alias = (t && (t->kind == TY_PTR || t->kind == TY_ARRAY) && t->elem == TY_STRUCT &&
                                   t->name && qname_uses_hidden_module_alias(s, t->name));
    int hidden_ptr_enum_alias = (t && (t->kind == TY_PTR || t->kind == TY_ARRAY) && t->elem == TY_ENUM &&
                                 t->name && qname_uses_hidden_module_alias(s, t->name));
    resolve_array_len_expr(s, t, line, col);
    if (t && t->kind == TY_ARRAY)
    {
        Type elem = type_immediate_elem(*t);
        if (elem.kind != TY_UNKNOWN)
        {
            validate_type_ref(s, &elem, line, col, 0);
            type_set_array_elem(t, elem);
        }
    }
    if (t && t->kind == TY_PACKAGE)
    {
        if (t->package_count <= 0)
            sema_error(s, line, col, 1, "Invalid Type", "Object.Package requires an initializer or explicit Package element types");
        for (int i = 0; i < t->package_count; i++)
            validate_type_ref(s, &t->package_elems[i], line, col, 0);
    }
    resolve_named_type(s, t);
    if (t->nullable && t->kind != TY_STRING && t->kind != TY_CLASS)
        sema_error(s, line, col, 1, "Invalid Nullable Type", "Only references can be nullable");
    if (t->kind == TY_UNKNOWN)
        sema_error(s, line, col, 1, "Invalid Type", "Type not specified");
    if (!allow_void && t->kind == TY_VOID)
        sema_error(s, line, col, 1, "Invalid Type", "Void not allowed here");
    if (t->kind == TY_ARRAY && t->elem == TY_UNKNOWN)
        sema_error(s, line, col, 1, "Invalid Type", "Array element type unknown");
    if (t->kind == TY_PACKAGE && t->package_count <= 0)
        sema_error(s, line, col, 1, "Invalid Type", "Package element types unknown");
    if (t->kind == TY_CLASS)
    {
        if (t->sub && t->name && kn_strcmp(t->name, "IO.Async.Task") == 0)
            validate_type_ref(s, t->sub, line, col, 1);
        if (hidden_class_alias)
        {
            sema_error(s, line, col, 1, "Unknown Type", "Class or interface not found");
            t->kind = TY_UNKNOWN;
            t->name = 0;
            return;
        }
        ClassDecl *c = find_class(s, t->name);
        InterfaceDecl *it = find_interface(s, t->name);
        if (!c && !it)
            sema_error(s, line, col, 1, "Unknown Type", "Class or interface not found");
        else if (c && c->is_static_class)
            sema_error(s, line, col, 1, "Invalid Type", "Static class cannot be used as a value type");
        else if (c)
            t->name = class_qname(c);
        else
            t->name = interface_qname(it);
    }
    if (t->kind == TY_STRUCT)
    {
        if (hidden_struct_alias)
        {
            sema_error(s, line, col, 1, "Unknown Type", "Struct not found");
            t->kind = TY_UNKNOWN;
            t->name = 0;
            return;
        }
        StructDecl *st = find_struct(s, t->name);
        if (!st)
            sema_error(s, line, col, 1, "Unknown Type", "Struct not found");
        else
            t->name = struct_qname(st);
    }
    if (t->kind == TY_ENUM)
    {
        if (hidden_enum_alias)
        {
            sema_error(s, line, col, 1, "Unknown Type", "Enum not found");
            t->kind = TY_UNKNOWN;
            t->name = 0;
            return;
        }
        EnumDecl *en = find_enum(s, t->name);
        if (!en)
            sema_error(s, line, col, 1, "Unknown Type", "Enum not found");
        else
            t->name = enum_qname(en);
    }
    if ((t->kind == TY_PTR || t->kind == TY_ARRAY) && t->name)
    {
        if (t->elem == TY_CLASS)
        {
            if (hidden_ptr_class_alias)
            {
                sema_error(s, line, col, 1, "Unknown Type", "Class or interface not found");
                t->elem = TY_UNKNOWN;
                t->name = 0;
                return;
            }
            ClassDecl *c = find_class(s, t->name);
            InterfaceDecl *it = find_interface(s, t->name);
            if (!c && !it)
                sema_error(s, line, col, 1, "Unknown Type", "Class or interface not found");
            else if (c && c->is_static_class)
                sema_error(s, line, col, 1, "Invalid Type", "Static class cannot be used as a value type");
            else if (c)
                t->name = class_qname(c);
            else
                t->name = interface_qname(it);
        }
        if (t->elem == TY_STRUCT)
        {
            if (hidden_ptr_struct_alias)
            {
                sema_error(s, line, col, 1, "Unknown Type", "Struct not found");
                t->elem = TY_UNKNOWN;
                t->name = 0;
                return;
            }
            StructDecl *st = find_struct(s, t->name);
            if (!st)
                sema_error(s, line, col, 1, "Unknown Type", "Struct not found");
            else
                t->name = struct_qname(st);
        }
        if (t->elem == TY_ENUM)
        {
            if (hidden_ptr_enum_alias)
            {
                sema_error(s, line, col, 1, "Unknown Type", "Enum not found");
                t->elem = TY_UNKNOWN;
                t->name = 0;
                return;
            }
            EnumDecl *en = find_enum(s, t->name);
            if (!en)
                sema_error(s, line, col, 1, "Unknown Type", "Enum not found");
            else
                t->name = enum_qname(en);
        }
    }
    if (t->kind == TY_ARRAY && (t->elem == TY_CLASS || t->elem == TY_STRUCT || t->elem == TY_ENUM) && !t->name)
        sema_error(s, line, col, 1, "Invalid Type", "Array element name missing");
    if (!type_supported(*t))
        sema_error(s, line, col, 1, "Unsupported Type", "Type not supported yet");
}

static void validate_param_defaults(Sema *s, ParamList *params, int line, int col, int variadic)
{
    if (!s || !params) return;
    int saw_default = 0;
    for (int i = 0; i < params->count; i++)
    {
        Param *pr = &params->items[i];
        int pr_line = pr->line > 0 ? pr->line : line;
        int pr_col = pr->col > 0 ? pr->col : col;
        validate_type_ref(s, &pr->type, pr_line, pr_col, 0);
        if (pr->default_value)
        {
            saw_default = 1;
            bind_default_literal_type(s, pr->default_value, pr->type, "Default literal requires parameter type");
            {
                Type dt = sema_expr_with_expected(s, pr->default_value, pr->type, "Default literal requires parameter type");
                check_int_to_ptr_safety(s, pr->type, dt, pr->default_value);
                if (!type_assignable(s, pr->type, dt))
                    sema_error(s, pr->default_value->line, pr->default_value->col, 1,
                               "Type Mismatch", type_mismatch_detail(pr->type, dt));
                check_implicit_conversion(s, pr->type, pr->default_value);
            }
        }
        else if (saw_default && !(variadic && i == params->count - 1))
        {
            sema_error(s, pr_line, pr_col, 1, "Invalid Default Parameter",
                       "Parameters with default values must appear after required parameters");
        }
    }
}

static bool sema_ffi_type_supported(Sema *s, Type type)
{
    if (type.kind == TY_ENUM)
    {
        EnumDecl *en = find_enum(s, type.name);
        if (!en)
            return false;
        type = en->underlying;
    }
    return kn_ffi_abi_type_supported(type, s && s->target_pointer_bits ? s->target_pointer_bits : 64);
}

static void validate_ffi_signature(Sema *s, Func *f)
{
    if (!s || !f)
        return;
    if (!f->is_extern && !(f->is_delegate && f->delegate_abi == KN_DELEGATE_ABI_C))
        return;
    if (!sema_ffi_type_supported(s, f->ret_type))
        sema_error(s, f->line, f->col, 1, "Unsupported Type",
                   "C ABI return type is not supported by FFI v1; pass aggregates through pointers");
    for (int i = 0; i < f->params.count; i++)
    {
        Param *param = &f->params.items[i];
        if (!sema_ffi_type_supported(s, param->type))
            sema_error(s,
                       param->line > 0 ? param->line : f->line,
                       param->col > 0 ? param->col : f->col,
                       1,
                       "Unsupported Type",
                       "C ABI parameter type is not supported by FFI v1; pass aggregates through pointers");
    }
}

typedef struct
{
    const char *name;
    uint32_t target_mask;
    int keep_kind;
    int repeatable;
    int builtin_kind;
} BuiltinMetaSpec;

enum
{
    KN_BUILTIN_META_LINK_NAME = 1,
    KN_BUILTIN_META_LINK_LIB = 2,
    KN_BUILTIN_META_LINK_FILE = 3,
    KN_BUILTIN_META_SYMBOL_NAME = 4,
    KN_BUILTIN_META_LINK_LIB_TARGET = 5,
    KN_BUILTIN_META_LINK_FILE_TARGET = 6,
    KN_BUILTIN_META_CAST = 7,
    KN_BUILTIN_META_OVERLOAD = 8,
    KN_BUILTIN_META_VARIADIC = 9
};

typedef struct
{
    const BuiltinMetaSpec *builtin;
    MetaDecl *meta;
    const char *qname;
    const char *short_name;
    uint32_t target_mask;
    int keep_kind;
    int repeatable;
} ResolvedMetaSpec;

static bool is_float_kind(TypeKind k);

static const BuiltinMetaSpec g_builtin_metas[] = {
    { "LinkName",   KN_META_TARGET_EXTERN_FUNCTION,   KN_META_KEEP_COMPILE, 0, KN_BUILTIN_META_LINK_NAME },
    { "LinkLib",    KN_META_TARGET_EXTERN_FUNCTION,   KN_META_KEEP_COMPILE, 1, KN_BUILTIN_META_LINK_LIB },
    { "LinkFile",   KN_META_TARGET_EXTERN_FUNCTION,   KN_META_KEEP_COMPILE, 1, KN_BUILTIN_META_LINK_FILE },
    { "LinkLibTarget",  KN_META_TARGET_EXTERN_FUNCTION, KN_META_KEEP_COMPILE, 1, KN_BUILTIN_META_LINK_LIB_TARGET },
    { "LinkFileTarget", KN_META_TARGET_EXTERN_FUNCTION, KN_META_KEEP_COMPILE, 1, KN_BUILTIN_META_LINK_FILE_TARGET },
    { "SymbolName", KN_META_TARGET_FUNCTION | KN_META_TARGET_DELEGATE_FUNCTION | KN_META_TARGET_METHOD, KN_META_KEEP_COMPILE, 0, KN_BUILTIN_META_SYMBOL_NAME },
    { "Overload",   KN_META_TARGET_FUNCTION | KN_META_TARGET_METHOD, KN_META_KEEP_COMPILE, 0, KN_BUILTIN_META_OVERLOAD },
    { "Variadic",   KN_META_TARGET_FUNCTION | KN_META_TARGET_METHOD, KN_META_KEEP_COMPILE, 0, KN_BUILTIN_META_VARIADIC },
    { "Cast",       KN_META_TARGET_METHOD,            KN_META_KEEP_COMPILE, 0, KN_BUILTIN_META_CAST }
};

static bool attr_is_named(const Attribute *a, const char *name)
{
    if (!a || !name)
        return false;
    const char *resolved = a->resolved_name ? qname_last_component(a->resolved_name) : 0;
    const char *raw = a->name ? qname_last_component(a->name) : 0;
    return (resolved && kn_strcmp(resolved, name) == 0) ||
           (raw && kn_strcmp(raw, name) == 0);
}

static bool method_has_attr(const Method *m, const char *name)
{
    if (!m || !name)
        return false;
    for (int i = 0; i < m->attrs.count; i++)
        if (attr_is_named(&m->attrs.items[i], name))
            return true;
    return false;
}

static const char *attr_string_literal_value(const Attribute *a)
{
    if (!a || a->args.count != 1 || !a->args.items[0])
        return 0;
    Expr *arg = a->args.items[0];
    if (arg->kind != EXPR_STRING || !arg->v.str_val.ptr)
        return 0;
    return arg->v.str_val.ptr;
}

static const char *attr_list_string_value(const AttrList *attrs, const char *name)
{
    if (!attrs || !name)
        return 0;
    for (int i = 0; i < attrs->count; i++)
    {
        if (!attr_is_named(&attrs->items[i], name))
            continue;
        return attr_string_literal_value(&attrs->items[i]);
    }
    return 0;
}

static bool attr_list_has_named(const AttrList *attrs, const char *name)
{
    if (!attrs || !name)
        return false;
    for (int i = 0; i < attrs->count; i++)
        if (attr_is_named(&attrs->items[i], name))
            return true;
    return false;
}

static const char *method_symbol_identity(const Method *m)
{
    if (!m || !m->symbol_name || !m->symbol_name[0])
        return 0;
    return m->symbol_name;
}

static void attr_error_at(Sema *s, const KnSource *src, int owner_line, int owner_col, const Attribute *a,
                          const char *title, const char *detail)
{
    int line = owner_line;
    int col = owner_col;
    if (a && a->args.count > 0 && a->args.items[0])
    {
        line = a->args.items[0]->line;
        col = a->args.items[0]->col;
    }
    const KnSource *prev_src = s ? s->src : 0;
    if (s)
        s->src = src ? src : prev_src;
    sema_error(s, line, col, 1, title, detail);
    if (s)
        s->src = prev_src;
}

static bool meta_literal_expr(Expr *e)
{
    if (!e) return false;
    switch (e->kind)
    {
    case EXPR_INT:
    case EXPR_FLOAT:
    case EXPR_BOOL:
    case EXPR_CHAR:
    case EXPR_STRING:
        return true;
    case EXPR_MEMBER:
        return e->v.member.is_enum_const != 0;
    default:
        return false;
    }
}

static bool meta_param_type_supported(Type t)
{
    if (t.kind == TY_BOOL || t.kind == TY_CHAR || t.kind == TY_STRING)
        return true;
    if (is_integer_kind(t.kind) || is_float_kind(t.kind))
        return true;
    if (t.kind == TY_ENUM)
        return true;
    return false;
}

static const BuiltinMetaSpec *find_builtin_meta(const char *name)
{
    const char *short_name = qname_last_component(name);
    if (!short_name || short_name != name)
        return 0;
    for (int i = 0; i < (int)(sizeof(g_builtin_metas) / sizeof(g_builtin_metas[0])); i++)
        if (kn_strcmp(g_builtin_metas[i].name, short_name) == 0)
            return &g_builtin_metas[i];
    return 0;
}

static MetaDecl *find_user_meta(Sema *s, const char *name)
{
    if (!s || !s->metas || !name) return 0;

    const char *short_name = qname_last_component(name);
    int has_qualifier = short_name != name;
    if (has_qualifier)
    {
        for (int i = 0; i < s->metas->count; i++)
        {
            MetaDecl *m = &s->metas->items[i];
            if (m->qname && kn_strcmp(m->qname, name) == 0)
                return m;
        }
        return 0;
    }

    MetaDecl *fallback = 0;
    for (int i = 0; i < s->metas->count; i++)
    {
        MetaDecl *m = &s->metas->items[i];
        if (!m->name || kn_strcmp(m->name, name) != 0)
            continue;
        if (m->unit && s->current_unit && kn_strcmp(m->unit, s->current_unit) == 0)
            return m;
        if (!fallback)
            fallback = m;
    }
    return fallback;
}

static int meta_target_matches(uint32_t spec_mask, uint32_t owner_mask)
{
    if (owner_mask == KN_META_TARGET_EXTERN_FUNCTION)
        return (spec_mask & (KN_META_TARGET_EXTERN_FUNCTION | KN_META_TARGET_FUNCTION)) != 0;
    if (owner_mask == KN_META_TARGET_DELEGATE_FUNCTION)
        return (spec_mask & (KN_META_TARGET_DELEGATE_FUNCTION | KN_META_TARGET_FUNCTION)) != 0;
    return (spec_mask & owner_mask) != 0;
}

static int count_required_meta_params(const ParamList *params)
{
    int required = 0;
    if (!params) return 0;
    for (int i = 0; i < params->count; i++)
        if (!params->items[i].default_value)
            required++;
    return required;
}

static int resolve_meta_spec(Sema *s, const char *name, ResolvedMetaSpec *out)
{
    if (!out) return 0;
    kn_memset(out, 0, sizeof(*out));
    if (!name) return 0;

    {
        const BuiltinMetaSpec *builtin = find_builtin_meta(name);
        if (builtin)
        {
            out->builtin = builtin;
            out->qname = builtin->name;
            out->short_name = builtin->name;
            out->target_mask = builtin->target_mask;
            out->keep_kind = builtin->keep_kind;
            out->repeatable = builtin->repeatable;
            return 1;
        }
    }

    {
        MetaDecl *meta = find_user_meta(s, name);
        if (!meta)
            return 0;
        out->meta = meta;
        out->qname = meta->qname ? meta->qname : meta->name;
        out->short_name = meta->name;
        out->target_mask = meta->target_mask;
        out->keep_kind = meta->keep_kind;
        out->repeatable = meta->repeatable;
        return 1;
    }
}

static void validate_meta_constant_expr(Sema *s, const KnSource *src, int owner_line, int owner_col,
                                        const Attribute *a, Expr *expr, Type expected, const char *meta_name)
{
    if (!expr)
        return;
    bind_default_literal_type(s, expr, expected, "Meta argument requires declared parameter type");
    {
        Type got = sema_expr_with_expected(s, expr, expected, "Meta argument requires declared parameter type");
        check_int_to_ptr_safety(s, expected, got, expr);
        if (!type_assignable(s, expected, got))
        {
            attr_error_at(s, src, owner_line, owner_col, a, "Invalid Attribute", type_mismatch_detail(expected, got));
            return;
        }
        check_implicit_conversion(s, expected, expr);
    }
    if (!meta_literal_expr(expr))
    {
        char detail[160];
        size_t off = 0;
        detail[0] = 0;
        kn_append(detail, sizeof(detail), &off, meta_name ? meta_name : "Meta");
        kn_append(detail, sizeof(detail), &off, " requires compile-time literal arguments");
        attr_error_at(s, src, owner_line, owner_col, a, "Invalid Attribute", detail);
    }
}

static void validate_meta_decl(Sema *s, MetaDecl *m)
{
    if (!s || !m) return;
    const KnSource *prev_src = s->src;
    const char *prev_unit = s->current_unit;
    s->src = m->src ? m->src : prev_src;
    s->current_unit = m->unit;

    if (find_builtin_meta(m->name))
        sema_error(s, m->line, m->col, 1, "Invalid Meta", "Built-in Meta names cannot be redefined");
    if (m->target_mask == KN_META_TARGET_NONE)
        sema_error(s, m->line, m->col, 1, "Invalid Meta", "Meta declaration must define at least one On target");
    if (m->keep_kind == KN_META_KEEP_NONE)
        sema_error(s, m->line, m->col, 1, "Invalid Meta", "Meta declaration must define a Keep mode");

    for (int i = 0; i < m->params.count; i++)
    {
        Param *pr = &m->params.items[i];
        validate_type_ref(s, &pr->type, m->line, m->col, 0);
        if (!meta_param_type_supported(pr->type))
            sema_error(s, m->line, m->col, 1, "Invalid Meta", "Meta parameters only support literal-friendly types");
        for (int j = 0; j < i; j++)
        {
            if (kn_strcmp(m->params.items[j].name, pr->name) == 0)
                sema_error(s, m->line, m->col, 1, "Duplicate Parameter", "Meta parameter already defined");
        }
        if (pr->default_value)
            validate_meta_constant_expr(s, m->src, m->line, m->col, 0, pr->default_value, pr->type, m->name);
    }

    s->current_unit = prev_unit;
    s->src = prev_src;
}

static void validate_attr_list(Sema *s, AttrList *attrs, uint32_t owner_mask,
                               const KnSource *owner_src, int owner_line, int owner_col, Func *func_owner)
{
    if (!s || !attrs) return;

    for (int i = 0; i < attrs->count; i++)
    {
        Attribute *a = &attrs->items[i];
        ResolvedMetaSpec spec;
        if (!resolve_meta_spec(s, a->name, &spec))
        {
            attr_error_at(s, owner_src, owner_line, owner_col, a, "Unknown Attribute", "Meta not declared");
            continue;
        }

        a->resolved_name = spec.qname;

        if (!meta_target_matches(spec.target_mask, owner_mask))
        {
            char detail[200];
            size_t off = 0;
            detail[0] = 0;
            kn_append(detail, sizeof(detail), &off, spec.short_name ? spec.short_name : "Meta");
            kn_append(detail, sizeof(detail), &off, " is not valid on this declaration");
            attr_error_at(s, owner_src, owner_line, owner_col, a, "Invalid Attribute", detail);
            continue;
        }

        if (!spec.repeatable)
        {
            for (int j = 0; j < i; j++)
            {
                Attribute *prev = &attrs->items[j];
                if (prev->resolved_name && a->resolved_name &&
                    kn_strcmp(prev->resolved_name, a->resolved_name) == 0)
                {
                    attr_error_at(s, owner_src, owner_line, owner_col, a, "Invalid Attribute",
                                  "Meta is not Repeatable on this declaration");
                    break;
                }
            }
        }

        if (spec.builtin)
        {
            if (spec.builtin->builtin_kind == KN_BUILTIN_META_LINK_LIB ||
                spec.builtin->builtin_kind == KN_BUILTIN_META_LINK_FILE)
            {
                if (a->args.count <= 0)
                {
                    attr_error_at(s, owner_src, owner_line, owner_col, a, "Invalid Attribute",
                                  "LinkLib and LinkFile require at least one string literal argument");
                    continue;
                }
                for (int ai = 0; ai < a->args.count; ai++)
                    validate_meta_constant_expr(s, owner_src, owner_line, owner_col, a, a->args.items[ai], type_make(TY_STRING), spec.short_name);
                continue;
            }

            if (spec.builtin->builtin_kind == KN_BUILTIN_META_LINK_LIB_TARGET ||
                spec.builtin->builtin_kind == KN_BUILTIN_META_LINK_FILE_TARGET)
            {
                if (a->args.count < 2)
                {
                    attr_error_at(s, owner_src, owner_line, owner_col, a, "Invalid Attribute",
                                  "LinkLibTarget and LinkFileTarget require a target string followed by one or more string literal arguments");
                    continue;
                }
                for (int ai = 0; ai < a->args.count; ai++)
                    validate_meta_constant_expr(s, owner_src, owner_line, owner_col, a, a->args.items[ai], type_make(TY_STRING), spec.short_name);
                continue;
            }

            if (spec.builtin->builtin_kind == KN_BUILTIN_META_CAST)
            {
                if (a->args.count != 0)
                    attr_error_at(s, owner_src, owner_line, owner_col, a, "Invalid Attribute",
                                  "Cast requires no arguments");
                continue;
            }

            if (spec.builtin->builtin_kind == KN_BUILTIN_META_OVERLOAD ||
                spec.builtin->builtin_kind == KN_BUILTIN_META_VARIADIC)
            {
                if (a->args.count != 0)
                {
                    attr_error_at(s, owner_src, owner_line, owner_col, a, "Invalid Attribute",
                                  spec.builtin->builtin_kind == KN_BUILTIN_META_VARIADIC ?
                                      "Variadic requires no arguments" :
                                      "Overload requires no arguments");
                }
                continue;
            }

            if (a->args.count != 1)
            {
                attr_error_at(s, owner_src, owner_line, owner_col, a, "Invalid Attribute",
                              "Built-in Meta requires exactly one string literal argument");
                continue;
            }
            validate_meta_constant_expr(s, owner_src, owner_line, owner_col, a, a->args.items[0], type_make(TY_STRING), spec.short_name);
            if (func_owner && a->args.items[0] && a->args.items[0]->kind == EXPR_STRING)
            {
                const char *value = a->args.items[0]->v.str_val.ptr;
                if (spec.builtin->builtin_kind == KN_BUILTIN_META_LINK_NAME)
                    func_owner->extern_symbol = value;
                else if (spec.builtin->builtin_kind == KN_BUILTIN_META_SYMBOL_NAME)
                {
                    if (func_owner->is_delegate && func_owner->delegate_abi == KN_DELEGATE_ABI_C)
                        func_owner->delegate_symbol_name = value;
                    else
                        func_owner->symbol_name = value;
                }
            }
            continue;
        }

        if (spec.meta)
        {
            int required = count_required_meta_params(&spec.meta->params);
            if (a->args.count < required || a->args.count > spec.meta->params.count)
            {
                attr_error_at(s, owner_src, owner_line, owner_col, a, "Invalid Attribute",
                              "Meta argument count does not match declaration");
                continue;
            }
            for (int ai = 0; ai < a->args.count; ai++)
            {
                Param *pr = &spec.meta->params.items[ai];
                validate_meta_constant_expr(s, owner_src, owner_line, owner_col, a, a->args.items[ai], pr->type, spec.short_name);
            }
        }
    }
}

static int validate_variadic(Sema *s, ParamList *params, int line, int col)
{
    Param *last = params->count ? params->items + params->count - 1 : 0;
    if (!last || last->type.kind != TY_ARRAY || last->type.array_len >= 0)
    {
        sema_error(s, line, col, 1, "Invalid Variadic",
                   "Use an unsized array for the final variadic parameter");
        return 0;
    }
    if (last->default_value)
    {
        sema_error(s, line, col, 1, "Invalid Variadic", "The variadic parameter cannot have a default value");
        return 0;
    }
    return 1;
}

static void validate_func_attrs(Sema *s, Func *f)
{
    if (!s || !f)
        return;
    int has_symbol_name = attr_list_has_named(&f->attrs, "SymbolName") ? 1 : 0;
    f->extern_symbol = 0;
    f->delegate_symbol_name = 0;
    f->symbol_name = 0;
    f->is_overload = 0;
    f->is_variadic = 0;
    validate_attr_list(s, &f->attrs,
                       f->is_extern ? KN_META_TARGET_EXTERN_FUNCTION :
                       (f->is_delegate ? KN_META_TARGET_DELEGATE_FUNCTION : KN_META_TARGET_FUNCTION),
                       f->src, f->line, f->col, f);
    f->is_overload = attr_list_has_named(&f->attrs, "Overload") ? 1 : 0;
    f->is_variadic = attr_list_has_named(&f->attrs, "Variadic") ? 1 : 0;
    if (!f->symbol_name)
        f->symbol_name = attr_list_string_value(&f->attrs, "SymbolName");
    if (has_symbol_name && !f->is_overload && !(f->is_delegate && f->delegate_abi == KN_DELEGATE_ABI_C))
        sema_error(s, f->line, f->col, 1, "Invalid Attribute", "SymbolName is only valid on overloads or Delegate ... By C");
    if (f->is_overload && (!f->symbol_name || !f->symbol_name[0]))
        sema_error(s, f->line, f->col, 1, "Invalid Overload", "Overloaded function requires SymbolName");
    if (f->is_delegate && f->is_overload)
        sema_error(s, f->line, f->col, 1, "Invalid Overload", "Delegate function cannot use Overload");
    if (f->is_variadic)
        f->is_variadic = !f->is_extern && !f->is_delegate && validate_variadic(s, &f->params, f->line, f->col);
}

static void validate_interface_decl(Sema *s, InterfaceDecl *i)
{
    if (!i) return;
    s->src = i->src;
    ClassDecl *prev_class = s->current_class;
    const char *prev_unit = s->current_unit;
    int prev_static = s->current_is_static;
    s->current_class = 0;
    s->current_unit = i->unit;
    s->current_is_static = 1;
    validate_attr_list(s, &i->attrs, KN_META_TARGET_INTERFACE, i->src, i->line, i->col, 0);
    for (int a = 0; a < i->methods.count; a++)
    {
        Method *m = &i->methods.items[a];
        int has_symbol_name = attr_list_has_named(&m->attrs, "SymbolName") ? 1 : 0;
        validate_attr_list(s, &m->attrs, KN_META_TARGET_METHOD,
                           m->src ? m->src : i->src, m->line, m->col, 0);
        m->is_overload = attr_list_has_named(&m->attrs, "Overload") ? 1 : 0;
        m->symbol_name = attr_list_string_value(&m->attrs, "SymbolName");
        validate_type_ref(s, &m->ret_type, m->line, m->col, 1);
        m->is_variadic = method_has_attr(m, "Variadic") && validate_variadic(s, &m->params, m->line, m->col);
        validate_param_defaults(s, &m->params, m->line, m->col, m->is_variadic);
        if (!m->is_abstract)
            sema_error(s, m->line, m->col, 1, "Invalid Interface", "Interface methods must be abstract");
        if (has_symbol_name && !m->is_overload)
            sema_error(s, m->line, m->col, 1, "Invalid Attribute", "SymbolName is only valid on overloads");
        if (m->is_overload && (!m->symbol_name || !m->symbol_name[0]))
            sema_error(s, m->line, m->col, 1, "Invalid Overload", "Overloaded method requires SymbolName");
        for (int b = 0; b < a; b++)
        {
            Method *prev = &i->methods.items[b];
            if (!methods_share_visible_name(prev, m))
                continue;
            if (!methods_can_overload(prev, m))
                sema_error(s, m->line, m->col, 1, "Duplicate Method", "Interface method already defined");
            else
            {
                if (params_equal(&prev->params, &m->params))
                    sema_error(s, m->line, m->col, 1, "Duplicate Method", "Overload with the same parameter types already defined");
                {
                    const char *prev_symbol = method_symbol_identity(prev);
                    const char *cur_symbol = method_symbol_identity(m);
                    if (prev_symbol && cur_symbol && kn_strcmp(prev_symbol, cur_symbol) == 0)
                        sema_error(s, m->line, m->col, 1, "Duplicate Method", "Overloaded methods must use unique SymbolName values");
                }
            }
        }
    }
    s->current_class = prev_class;
    s->current_unit = prev_unit;
    s->current_is_static = prev_static;
}

static void validate_enum_decl(Sema *s, EnumDecl *e)
{
    if (!e) return;
    s->src = e->src;
    const char *prev_unit = s->current_unit;
    s->current_unit = e->unit;
    validate_attr_list(s, &e->attrs, KN_META_TARGET_ENUM, e->src, e->line, e->col, 0);
    validate_type_ref(s, &e->underlying, e->line, e->col, 0);
    if (!is_integer_kind(e->underlying.kind))
        sema_error(s, e->line, e->col, 1, "Invalid Enum", "Enum underlying type must be integer");
    for (int i = 0; i < e->items.count; i++)
    {
        EnumItem *it = &e->items.items[i];
        for (int j = 0; j < i; j++)
            if (kn_strcmp(e->items.items[j].name, it->name) == 0)
                sema_error(s, it->line, it->col, 1, "Duplicate Enum", "Enum member already defined");
    }
    s->current_unit = prev_unit;
}

static void validate_struct_decl(Sema *s, StructDecl *st)
{
    if (!st) return;
    s->src = st->src;
    const char *prev_unit = s->current_unit;
    s->current_unit = st->unit;
    validate_attr_list(s, &st->attrs, KN_META_TARGET_STRUCT, st->src, st->line, st->col, 0);
    if (st->align > 0 && (st->align & (st->align - 1)) != 0)
        sema_error(s, st->line, st->col, 1, "Invalid Align", "Align must be power of two");
    for (int i = 0; i < st->fields.count; i++)
    {
        Field *f = &st->fields.items[i];
        validate_attr_list(s, &f->attrs, KN_META_TARGET_FIELD,
                           f->src ? f->src : st->src, f->line, f->col, 0);
        validate_type_ref(s, &f->type, f->line, f->col, 0);
        for (int j = 0; j < i; j++)
            if (kn_strcmp(st->fields.items[j].name, f->name) == 0)
                sema_error(s, f->line, f->col, 1, "Duplicate Field", "Field already defined");
    }
    s->current_unit = prev_unit;
}

static void normalize_class_bases(Sema *s, ClassDecl *c)
{
    if (!c || !c->base) return;
    ClassDecl *base = kn_strcmp(c->base, "IO.Type.Object.Class") == 0
        ? find_class(s, c->base)
        : find_visible_class(s, c->base);
    if (base)
    {
        c->base = class_qname(base);
        return;
    }
    InterfaceDecl *iface = find_visible_interface(s, c->base);
    if (iface)
    {
        class_add_interface(c, interface_qname(iface));
        c->base = 0;
        return;
    }
    sema_error(s, c->line, c->col, 1, "Unknown Base", "Base class or interface not found");
}

static void apply_default_object_base(Sema *s)
{
    if (!s || !s->classes) return;
    if (!find_class(s, "IO.Type.Object.Class"))
        return;
    for (int i = 0; i < s->classes->count; i++)
    {
        ClassDecl *c = &s->classes->items[i];
        if (kn_strcmp(c->name, "IO.Type.Object.Class") == 0)
            continue;
        if (c->is_static_class)
            continue;
        if (!c->base)
            c->base = "IO.Type.Object.Class";
    }
}

static bool class_has_impl(Sema *s, ClassDecl *c, const Method *sig)
{
    ClassDecl *owner = 0;
    int idx = -1;
    Method *m = find_method_sig_hierarchy(s, c, sig, &owner, &idx);
    return m && !m->is_abstract;
}

static InterfaceDecl *find_class_interface_decl(Sema *s, ClassDecl *owner,
                                                const char *name)
{
    if (!s || !owner || !name) return 0;
    InterfaceDecl *iface = find_interface(s, name);
    if (iface) return iface;
    const char *previous_unit = s->current_unit;
    s->current_unit = owner->unit;
    iface = find_visible_interface(s, name);
    s->current_unit = previous_unit;
    return iface;
}

static bool class_interface_seen_before(Sema *s, ClassDecl *root,
                                        ClassDecl *stop_owner, int stop_index,
                                        const char *interface_name)
{
    if (!s || !root || !stop_owner || !interface_name) return false;
    ClassDecl *current = root;
    int guard = 0;
    while (current && guard++ < 256)
    {
        int limit = current == stop_owner ? stop_index : current->interface_count;
        for (int i = 0; i < limit; i++)
        {
            InterfaceDecl *candidate =
                find_class_interface_decl(s, current, current->interfaces[i]);
            if (candidate &&
                kn_strcmp(interface_qname(candidate), interface_name) == 0)
                return true;
        }
        if (current == stop_owner || !current->base) break;
        current = find_class(s, current->base);
    }
    return false;
}

// Declaration storage pads nested literals, while value expressions keep
// their supplied descriptor lengths. Never reshape an existing array value.
static void bind_array_storage(Expr *literal, Type type)
{
    if (!literal || literal->kind != EXPR_ARRAY || type.kind != TY_ARRAY) return;
    if (type.array_len >= 0) literal->type = type;
    if (type.elem != TY_ARRAY) return;
    Type elem = type_immediate_elem(type);
    for (int i = 0; i < literal->v.array.items.count; i++)
        bind_array_storage(literal->v.array.items.items[i], elem);
}

static void validate_class_decl(Sema *s, ClassDecl *c)
{
    if (!c) return;
    s->src = c->src;
    ClassDecl *prev_class = s->current_class;
    const char *prev_unit = s->current_unit;
    int prev_static = s->current_is_static;
    s->current_class = c;
    s->current_unit = c->unit;
    s->current_is_static = 1;
    validate_attr_list(s, &c->attrs, KN_META_TARGET_CLASS, c->src, c->line, c->col, 0);
    normalize_class_bases(s, c);

    if (c->is_static_class)
    {
        if (c->base)
            sema_error(s, c->line, c->col, 1, "Invalid Static Class", "Static class cannot inherit from a base class");
        if (c->interface_count > 0)
            sema_error(s, c->line, c->col, 1, "Invalid Static Class", "Static class cannot implement interfaces");
        if (c->is_abstract || c->is_sealed)
            sema_error(s, c->line, c->col, 1, "Invalid Static Class", "Static class cannot be abstract or sealed");
    }

    if (c->base)
    {
        ClassDecl *b = find_class(s, c->base);
        if (!b)
            sema_error(s, c->line, c->col, 1, "Unknown Base", "Base class not found");
        if (b && b->is_sealed)
            sema_error(s, c->line, c->col, 1, "Invalid Inheritance", "Cannot inherit from sealed class");
        if (b == c)
            sema_error(s, c->line, c->col, 1, "Invalid Inheritance", "Class cannot inherit from itself");
    }

    // interfaces
    for (int i = 0; i < c->interface_count; i++)
    {
        const char *iface = c->interfaces[i];
        InterfaceDecl *iface_decl = find_visible_interface(s, iface);
        if (!iface_decl)
            sema_error(s, c->line, c->col, 1, "Unknown Interface", "Interface not found");
        else
            c->interfaces[i] = interface_qname(iface_decl);
        for (int j = 0; j < i; j++)
            if (kn_strcmp(c->interfaces[j], c->interfaces[i]) == 0)
                sema_error(s, c->line, c->col, 1, "Duplicate Interface", "Interface already listed");
    }

    // fields
    for (int i = 0; i < c->fields.count; i++)
    {
        Field *f = &c->fields.items[i];
        validate_attr_list(s, &f->attrs, KN_META_TARGET_FIELD,
                           f->src ? f->src : c->src, f->line, f->col, 0);
        validate_type_ref(s, &f->type, f->line, f->col, 0);
        if (c->is_static_class && !f->is_static)
            sema_error(s, f->line, f->col, 1, "Invalid Static Class", "Static class fields must be static");
        if (f->init)
        {
            int prev_field_static = s->current_is_static;
            s->current_is_static = f->is_static ? 1 : 0;
            Type init_t = sema_expr_with_expected(s, f->init, f->type, "Field initializer requires a type");
            check_implicit_conversion(s, f->type, f->init);
            s->current_is_static = prev_field_static;
            if (!f->is_static)
                sema_error(s, f->line, f->col, 1, "Field Initializer", "Only static field initializers are supported");
            else if (!type_assignable(s, f->type, init_t))
                sema_error(s, f->init->line, f->init->col, 1, "Type Mismatch", type_mismatch_detail(f->type, init_t));
            else
                bind_array_storage(f->init, f->type);
        }
        for (int j = 0; j < i; j++)
            if (kn_strcmp(c->fields.items[j].name, f->name) == 0)
                sema_error(s, f->line, f->col, 1, "Duplicate Field", "Field already defined");
    }

    // methods
    for (int i = 0; i < c->methods.count; i++)
    {
        Method *m = &c->methods.items[i];
        int has_symbol_name = attr_list_has_named(&m->attrs, "SymbolName") ? 1 : 0;
        validate_attr_list(s, &m->attrs, KN_META_TARGET_METHOD,
                           m->src ? m->src : c->src, m->line, m->col, 0);
        m->is_overload = attr_list_has_named(&m->attrs, "Overload") ? 1 : 0;
        m->symbol_name = attr_list_string_value(&m->attrs, "SymbolName");
        validate_type_ref(s, &m->ret_type, m->line, m->col, 1);
        m->is_variadic = method_has_attr(m, "Variadic") && validate_variadic(s, &m->params, m->line, m->col);
        validate_param_defaults(s, &m->params, m->line, m->col, m->is_variadic);
        int is_cast_method = method_has_attr(m, "Cast");

        if (is_cast_method)
        {
            Type owner_type = type_class(class_qname(c));

            if (m->is_constructor)
                sema_error(s, m->line, m->col, 1, "Invalid Cast Method", "Cast method cannot be a constructor");
            if (!m->is_static)
                sema_error(s, m->line, m->col, 1, "Invalid Cast Method", "Cast method must be static");
            if (m->access != ACC_PUBLIC)
                sema_error(s, m->line, m->col, 1, "Invalid Cast Method", "Cast method must be public");
            if (m->is_async)
                sema_error(s, m->line, m->col, 1, "Invalid Cast Method", "Cast method cannot be async");
            if (m->is_virtual || m->is_override || m->is_abstract || m->is_sealed)
                sema_error(s, m->line, m->col, 1, "Invalid Cast Method", "Cast method cannot be virtual/override/abstract/sealed");
            if (m->params.count != 1)
                sema_error(s, m->line, m->col, 1, "Invalid Cast Method", "Cast method must declare exactly one parameter");
            if (!type_equal(m->ret_type, owner_type))
                sema_error(s, m->line, m->col, 1, "Invalid Cast Method", "Cast method must return its owning class");
        }

        if (has_symbol_name && !m->is_overload)
            sema_error(s, m->line, m->col, 1, "Invalid Attribute", "SymbolName is only valid on overloads");
        if (m->is_overload && (!m->symbol_name || !m->symbol_name[0]))
            sema_error(s, m->line, m->col, 1, "Invalid Overload", "Overloaded method requires SymbolName");
        if (m->is_constructor && m->is_overload)
            sema_error(s, m->line, m->col, 1, "Invalid Overload", "Constructor cannot use Overload");

        if (m->is_constructor)
        {
            if (c->is_static_class)
                sema_error(s, m->line, m->col, 1, "Invalid Static Class", "Static class cannot declare constructors");
            if (m->is_static || m->is_virtual || m->is_override || m->is_abstract || m->is_sealed)
                sema_error(s, m->line, m->col, 1, "Invalid Constructor", "Constructor cannot be static/virtual/override/abstract/sealed");
            // duplicate ctor signature
            for (int j = 0; j < i; j++)
            {
                Method *prev = &c->methods.items[j];
                if (prev->is_constructor && params_equal(&prev->params, &m->params))
                    sema_error(s, m->line, m->col, 1, "Duplicate Constructor", "Constructor already defined");
            }
            continue;
        }

        if (c->is_static_class)
        {
            if (!m->is_static)
                sema_error(s, m->line, m->col, 1, "Invalid Static Class", "Static class methods must be static");
            if (m->is_virtual || m->is_override || m->is_abstract || m->is_sealed)
                sema_error(s, m->line, m->col, 1, "Invalid Static Class", "Static class methods cannot be virtual/override/abstract/sealed");
        }

        // duplicate method name in same class unless every participant is explicit overload
        for (int j = 0; j < i; j++)
        {
            Method *prev = &c->methods.items[j];
            if (prev->is_constructor)
                continue;
            if (!methods_share_visible_name(prev, m))
                continue;
            if (!methods_can_overload(prev, m))
                sema_error(s, m->line, m->col, 1, "Duplicate Method", "Method already defined");
            else
            {
                if (params_equal(&prev->params, &m->params))
                    sema_error(s, m->line, m->col, 1, "Duplicate Method", "Overload with the same parameter types already defined");
                {
                    const char *prev_symbol = method_symbol_identity(prev);
                    const char *cur_symbol = method_symbol_identity(m);
                    if (prev_symbol && cur_symbol && kn_strcmp(prev_symbol, cur_symbol) == 0)
                        sema_error(s, m->line, m->col, 1, "Duplicate Method", "Overloaded methods must use unique SymbolName values");
                }
                if (is_cast_method && method_has_attr(prev, "Cast") && params_equal(&prev->params, &m->params))
                    sema_error(s, m->line, m->col, 1, "Duplicate Cast Method", "Cast method with the same parameter types already defined");
            }
        }

        if (m->is_static && (m->is_virtual || m->is_override || m->is_abstract))
            sema_error(s, m->line, m->col, 1, "Invalid Modifier", "Static methods cannot be virtual/override/abstract");
        if (m->is_sealed && !m->is_override)
            sema_error(s, m->line, m->col, 1, "Invalid Modifier", "Sealed is only valid on override methods");
        if (m->is_abstract && !c->is_abstract)
            sema_error(s, m->line, m->col, 1, "Invalid Abstract", "Abstract method requires abstract class");

        ClassDecl *base_owner = 0;
        int base_idx = -1;
        Method *base_virtual = find_virtual_in_base(s, c, m, &base_owner, &base_idx);
        if (m->is_override)
        {
            if (!base_virtual)
                sema_error(s, m->line, m->col, 1, "Invalid Override", "No virtual base method to override");
            if (base_virtual && base_virtual->is_sealed)
                sema_error(s, m->line, m->col, 1, "Invalid Override", "Base method is sealed");
        }
        else
        {
            if (base_virtual)
                sema_error(s, m->line, m->col, 1, "Missing Override", "Method hides a virtual base method");
        }
    }

    // abstract requirements for concrete classes
    if (!c->is_static_class && !c->is_abstract)
    {
        // base abstract methods
        ClassDecl *base = c->base ? find_class(s, c->base) : 0;
        while (base)
        {
            for (int i = 0; i < base->methods.count; i++)
            {
                Method *bm = &base->methods.items[i];
                if (bm->is_constructor) continue;
                if (bm->is_abstract && !class_has_impl(s, c, bm))
                    sema_error(s, c->line, c->col, 1, "Abstract Method", "Class must implement abstract base method");
            }
            if (!base->base) break;
            base = find_class(s, base->base);
        }

        // Interface requirements remain active through abstract base classes.
        // A concrete derived class must therefore satisfy interfaces listed by
        // any class in its ancestry, not only interfaces repeated directly.
        ClassDecl *interface_owner = c;
        int interface_depth = 0;
        while (interface_owner && interface_depth++ < 256)
        {
            for (int i = 0; i < interface_owner->interface_count; i++)
            {
                InterfaceDecl *iface = find_class_interface_decl(
                    s, interface_owner, interface_owner->interfaces[i]);
                if (!iface ||
                    class_interface_seen_before(s, c, interface_owner, i,
                                                interface_qname(iface)))
                    continue;
                for (int m = 0; m < iface->methods.count; m++)
                {
                    Method *im = &iface->methods.items[m];
                    if (!class_has_impl(s, c, im))
                        sema_error(s, c->line, c->col, 1, "Interface Method", "Class must implement interface method");
                    else
                    {
                        ClassDecl *owner = 0;
                        int idx = -1;
                        Method *impl = find_method_sig_hierarchy(s, c, im, &owner, &idx);
                        if (impl && impl->access != ACC_PUBLIC)
                            sema_error(s, impl->line, impl->col, 1, "Interface Method", "Interface implementation must be public");
                    }
                }
            }
            if (!interface_owner->base) break;
            interface_owner = find_class(s, interface_owner->base);
        }
    }
    s->current_class = prev_class;
    s->current_unit = prev_unit;
    s->current_is_static = prev_static;
}

static Method *find_custom_cast_method_for_source(Sema *s, Type target, Type source,
                                                  const char **owner_out, int *index_out,
                                                  int *ambiguous_out)
{
    if (owner_out) *owner_out = 0;
    if (index_out) *index_out = -1;
    if (ambiguous_out) *ambiguous_out = 0;
    if (!s || target.kind != TY_CLASS || !target.name)
        return 0;

    ClassDecl *c = find_class(s, target.name);
    if (!c)
        return 0;

    Method *best = 0;
    for (int i = 0; i < c->methods.count; i++)
    {
        Method *m = &c->methods.items[i];
        if (!method_has_attr(m, "Cast"))
            continue;
        if (m->params.count != 1)
            continue;
        if (!type_assignable(s, m->params.items[0].type, source))
            continue;
        if (best)
        {
            if (ambiguous_out) *ambiguous_out = 1;
            return 0;
        }
        best = m;
        if (owner_out) *owner_out = class_qname(c);
        if (index_out) *index_out = i;
    }

    return best;
}

static void append_i64(char *buf, size_t cap, size_t *off, int64_t v)
{
    char tmp[32];
    int n = 0;
    if (v == 0)
        tmp[n++] = '0';
    else
    {
        int64_t x = v;
        if (x < 0) x = -x;
        while (x && n < (int)sizeof(tmp))
        {
            tmp[n++] = (char)('0' + (x % 10));
            x /= 10;
        }
        if (v < 0 && n < (int)sizeof(tmp))
            tmp[n++] = '-';
    }
    for (int i = n - 1; i >= 0; i--)
    {
        if (*off + 1 >= cap) break;
        buf[(*off)++] = tmp[i];
    }
    buf[*off] = 0;
}

// Undo the length-prefixed token encoding used by gen_request for user-facing
// names only. Keep the original spelling when the whole suffix is not valid.
static int generic_display_tokens(char *out, size_t *used, const char *s, size_t n, int depth)
{
    if (depth>48 || *used+n>=1024) return 0;
    size_t i=0;
    while (i<n && !(i+4<n && s[i]=='_' && s[i+1]=='_' && s[i+2]=='G' && s[i+3]=='_'))
        out[(*used)++]=s[i++];
    if (i==n) return 1;
    i+=4;
    out[(*used)++]='<';
    while (i<n)
    {
        size_t len=0;
        while (i<n && s[i]>='0' && s[i]<='9') {
            len=len*10+(s[i++]-'0');
            if (len>n) return 0;
        }
        if (!len || i>=n || s[i++]!='_' || len>n-i) return 0;
        if (s[i]=='_' && len>=2 && s[i+1]>='0' && s[i+1]<='9') {
            int token=0;
            for (size_t j=1; j<len; ++j) {
                if (s[i+j]<'0' || s[i+j]>'9' || token>1000) return 0;
                token=token*10+s[i+j]-'0';
            }
            char c=token==TOK_LBRACKET?'[':token==TOK_RBRACKET?']':token==TOK_STAR?'*':
                   token==TOK_COMMA?',':token==TOK_DOT?'.':token==TOK_LT?'<':token==TOK_GT?'>':0;
            if (!c) return 0;
            out[(*used)++]=c;
        } else if (!generic_display_tokens(out,used,s+i,len,depth+1)) return 0;
        i+=len;
        if (i<n && s[i]=='_') {
            if (++i==n) return 0;
            out[(*used)++]=',';
        }
    }
    out[(*used)++]='>';
    return 1;
}

static void append_display_name(char *buf, size_t cap, size_t *off, const char *name)
{
    char display[1024];
    size_t used=0;
    if (generic_display_tokens(display,&used,name,kn_strlen(name),0)) {
        display[used]=0;
        kn_append(buf,cap,off,display);
    } else kn_append(buf,cap,off,name);
}

static const char *type_name(Type t)
{
    char buf[1024];
    size_t off = 0;
    if (t.callable && t.sub)
    {
        kn_append(buf, sizeof(buf), &off, "Function<");
        kn_append(buf, sizeof(buf), &off, type_name(*t.sub));
        kn_append(buf, sizeof(buf), &off, "(");
        for (int i = 0; i < t.package_count; ++i)
        {
            if (i) kn_append(buf, sizeof(buf), &off, ",");
            kn_append(buf, sizeof(buf), &off, type_name(t.package_elems[i]));
        }
        kn_append(buf, sizeof(buf), &off, ")>");
    }
    else if ((t.kind == TY_CLASS || t.kind == TY_STRUCT || t.kind == TY_ENUM) && t.name)
    {
        append_display_name(buf, sizeof(buf), &off, t.name);
        if (is_async_task_type(t) && t.sub)
        {
            kn_append(buf, sizeof(buf), &off, "<");
            kn_append(buf, sizeof(buf), &off, type_name(*t.sub));
            kn_append(buf, sizeof(buf), &off, ">");
        }
    }
    else if (t.name && t.kind != TY_PTR && t.kind != TY_ARRAY)
    {
        append_display_name(buf, sizeof(buf), &off, t.name);
    }
    else if (t.kind == TY_PTR)
    {
        if ((t.elem == TY_CLASS || t.elem == TY_STRUCT || t.elem == TY_ENUM) && t.name)
            append_display_name(buf, sizeof(buf), &off, t.name);
        else
            kn_append(buf, sizeof(buf), &off, base_type_name(t.elem));
        int depth = t.ptr_depth > 0 ? t.ptr_depth : 1;
        for (int i = 0; i < depth; i++)
            kn_append(buf, sizeof(buf), &off, "*");
    }
    else if (t.kind == TY_ARRAY)
    {
        Type elem = type_immediate_elem(t);
        const char *elem_name = type_name(elem);
        kn_append(buf, sizeof(buf), &off, elem_name);
        kn_append(buf, sizeof(buf), &off, "[");
        if (t.array_len >= 0)
            append_i64(buf, sizeof(buf), &off, t.array_len);
        kn_append(buf, sizeof(buf), &off, "]");
    }
    else if (t.kind == TY_PACKAGE)
    {
        kn_append(buf, sizeof(buf), &off, "<");
        for (int i = 0; i < t.package_count; i++)
        {
            if (i > 0)
                kn_append(buf, sizeof(buf), &off, ",");
            kn_append(buf, sizeof(buf), &off, type_name(t.package_elems[i]));
        }
        kn_append(buf, sizeof(buf), &off, ">");
    }
    else
    {
        kn_append(buf, sizeof(buf), &off, base_type_name(t.kind));
    }

    if (t.nullable) kn_append(buf, sizeof(buf), &off, "?");
    char *out = (char *)kn_malloc(off + 1);
    if (!out) return "unknown";
    kn_memcpy(out, buf, off + 1);
    return out;
}

static const char *sema_detail(const char *a, const char *b, const char *c, const char *d)
{
    char buf[2112];
    size_t off = 0;
    kn_append(buf, sizeof(buf), &off, a);
    kn_append(buf, sizeof(buf), &off, b);
    kn_append(buf, sizeof(buf), &off, c);
    kn_append(buf, sizeof(buf), &off, d);
    char *out = (char *)kn_malloc(off + 1);
    if (!out) return "Type mismatch";
    kn_memcpy(out, buf, off + 1);
    return out;
}

static const char *type_mismatch_detail(Type expected, Type got)
{
    if (expected.callable == 1 && got.callable == 3)
        return "Safe callbacks accept only synchronous functions with safe signatures";
    return sema_detail("Expected ", type_name(expected), ", got ", type_name(got));
}

static const char *constraint_detail(Type argument, Type bound)
{
    return sema_detail(type_name(argument), " must satisfy ",
                       bound.name ? qname_last_component(bound.name) : type_name(bound), "");
}

static bool type_equal(Type a, Type b)
{
    if (a.nullable != b.nullable) return false;
    if (a.callable == 1 || b.callable == 1)
    {
        if (!a.callable || !b.callable || a.callable == 3 || b.callable == 3 ||
            a.package_count != b.package_count || !a.sub || !b.sub || !type_equal(*a.sub, *b.sub))
            return false;
        for (int i = 0; i < a.package_count; ++i)
            if (!type_equal(a.package_elems[i], b.package_elems[i])) return false;
        return true;
    }
    if (a.kind != b.kind) return false;
    if (a.kind == TY_ARRAY)
    {
        if (a.array_len != b.array_len) return false;
        return type_equal(type_immediate_elem(a), type_immediate_elem(b));
    }
    if (a.kind == TY_PACKAGE)
    {
        if (a.package_count != b.package_count) return false;
        for (int i = 0; i < a.package_count; i++)
            if (!type_equal(a.package_elems[i], b.package_elems[i]))
                return false;
        return true;
    }
    if (a.kind == TY_PTR)
    {
        if (a.elem != b.elem) return false;
        if (a.ptr_depth != b.ptr_depth) return false;
        if ((a.elem == TY_CLASS || a.elem == TY_STRUCT || a.elem == TY_ENUM) && a.name && b.name)
            return kn_strcmp(a.name, b.name) == 0;
        return true;
    }
    if (a.kind == TY_CLASS && a.name && b.name && kn_strcmp(a.name, "IO.Async.Task") == 0 &&
        kn_strcmp(a.name, b.name) == 0 && (a.sub || b.sub))
        return a.sub && b.sub && type_equal(*a.sub, *b.sub);
    if (a.kind == TY_CLASS || a.kind == TY_STRUCT || a.kind == TY_ENUM)
        return a.name && b.name && kn_strcmp(a.name, b.name) == 0;
    return true;
}

static bool type_supported(Type t)
{
    switch (t.kind)
    {
    case TY_VOID:
    case TY_BOOL:
    case TY_BYTE:
    case TY_CHAR:
    case TY_INT:
    case TY_FLOAT:
    case TY_F16:
    case TY_F32:
    case TY_F64:
    case TY_F128:
    case TY_I8:
    case TY_I16:
    case TY_I32:
    case TY_I64:
    case TY_U8:
    case TY_U16:
    case TY_U32:
    case TY_U64:
    case TY_ISIZE:
    case TY_USIZE:
    case TY_STRING:
    case TY_ANY:
    case TY_CLASS:
    case TY_STRUCT:
    case TY_ENUM:
    case TY_PTR:
        return true;
    case TY_ARRAY:
    {
        Type elem = type_immediate_elem(t);
        return elem.kind != TY_VOID && elem.kind != TY_UNKNOWN && type_supported(elem);
    }
    case TY_PACKAGE:
        if (t.package_count <= 0)
            return false;
        for (int i = 0; i < t.package_count; i++)
        {
            if (t.package_elems[i].kind == TY_VOID || t.package_elems[i].kind == TY_UNKNOWN)
                return false;
            if (!type_supported(t.package_elems[i]))
                return false;
        }
        return true;
    default:
        break;
    }
    return false;
}

static bool is_integer_kind(TypeKind k)
{
    switch (k)
    {
    case TY_BYTE:
    case TY_CHAR:
    case TY_INT:
    case TY_I8:
    case TY_I16:
    case TY_I32:
    case TY_I64:
    case TY_U8:
    case TY_U16:
    case TY_U32:
    case TY_U64:
    case TY_ISIZE:
    case TY_USIZE:
        return true;
    default:
        return false;
    }
}

static bool is_error_type(Type t)
{
    return t.kind == TY_CLASS && t.name && kn_strcmp(t.name, "IO.Error") == 0;
}

static bool is_async_task_type(Type t)
{
    return t.kind == TY_CLASS && t.name && kn_strcmp(t.name, "IO.Async.Task") == 0;
}

static bool builtin_is_vararg(KnBuiltinKind kind)
{
    switch (kind)
    {
    case KN_BUILTIN_IO_CONSOLE_PRINT:
    case KN_BUILTIN_IO_CONSOLE_PRINTLINE:
        return true;
    default:
        return false;
    }
}

static bool builtin_conv_target(KnBuiltinKind kind, Type *out)
{
    if (!out) return false;
    switch (kind)
    {
    case KN_BUILTIN_IO_TYPE_BOOL: *out = type_make(TY_BOOL); return true;
    case KN_BUILTIN_IO_TYPE_BYTE: *out = type_make(TY_BYTE); return true;
    case KN_BUILTIN_IO_TYPE_CHAR: *out = type_make(TY_CHAR); return true;
    case KN_BUILTIN_IO_TYPE_INT: *out = type_make(TY_INT); return true;
    case KN_BUILTIN_IO_TYPE_FLOAT: *out = type_make(TY_FLOAT); return true;
    case KN_BUILTIN_IO_TYPE_F16: *out = type_make(TY_F16); return true;
    case KN_BUILTIN_IO_TYPE_F32: *out = type_make(TY_F32); return true;
    case KN_BUILTIN_IO_TYPE_F64: *out = type_make(TY_F64); return true;
    case KN_BUILTIN_IO_TYPE_F128: *out = type_make(TY_F128); return true;
    case KN_BUILTIN_IO_TYPE_I8: *out = type_make(TY_I8); return true;
    case KN_BUILTIN_IO_TYPE_I16: *out = type_make(TY_I16); return true;
    case KN_BUILTIN_IO_TYPE_I32: *out = type_make(TY_I32); return true;
    case KN_BUILTIN_IO_TYPE_I64: *out = type_make(TY_I64); return true;
    case KN_BUILTIN_IO_TYPE_U8: *out = type_make(TY_U8); return true;
    case KN_BUILTIN_IO_TYPE_U16: *out = type_make(TY_U16); return true;
    case KN_BUILTIN_IO_TYPE_U32: *out = type_make(TY_U32); return true;
    case KN_BUILTIN_IO_TYPE_U64: *out = type_make(TY_U64); return true;
    case KN_BUILTIN_IO_TYPE_ISIZE: *out = type_make(TY_ISIZE); return true;
    case KN_BUILTIN_IO_TYPE_USIZE: *out = type_make(TY_USIZE); return true;
    case KN_BUILTIN_IO_TYPE_STRING: *out = type_make(TY_STRING); return true;
    case KN_BUILTIN_IO_TYPE_ANY: *out = type_make(TY_ANY); return true;
    default: return false;
    }
}

static bool is_unsigned_kind(TypeKind k)
{
    switch (k)
    {
    case TY_BYTE:
    case TY_CHAR:
    case TY_U8:
    case TY_U16:
    case TY_U32:
    case TY_U64:
    case TY_USIZE:
        return true;
    default:
        return false;
    }
}

static int int_bits(TypeKind k)
{
    switch (k)
    {
    case TY_BYTE:
    case TY_CHAR:
    case TY_I8:
    case TY_U8: return 8;
    case TY_I16:
    case TY_U16: return 16;
    case TY_I32:
    case TY_U32: return 32;
    case TY_INT:
    case TY_I64:
    case TY_U64:
    case TY_ISIZE:
    case TY_USIZE: return 64;
    default: return 0;
    }
}

static bool is_float_kind(TypeKind k)
{
    return k == TY_FLOAT || k == TY_F16 || k == TY_F32 || k == TY_F64 || k == TY_F128;
}

static int float_bits(TypeKind k)
{
    switch (k)
    {
    case TY_F16: return 16;
    case TY_F32: return 32;
    case TY_FLOAT:
    case TY_F64: return 64;
    case TY_F128: return 128;
    default: return 0;
    }
}

static bool is_numeric_kind(TypeKind k)
{
    return is_integer_kind(k) || is_float_kind(k);
}

static bool is_builtin_type_name(const char *name)
{
    if (!name) return false;
    return kn_strcmp(name, "bool") == 0 || kn_strcmp(name, "byte") == 0 || kn_strcmp(name, "char") == 0 ||
           kn_strcmp(name, "int") == 0 || kn_strcmp(name, "float") == 0 || kn_strcmp(name, "f16") == 0 ||
           kn_strcmp(name, "f32") == 0 || kn_strcmp(name, "f64") == 0 || kn_strcmp(name, "f128") == 0 ||
           kn_strcmp(name, "i8") == 0 ||
           kn_strcmp(name, "i16") == 0 || kn_strcmp(name, "i32") == 0 || kn_strcmp(name, "i64") == 0 ||
           kn_strcmp(name, "u8") == 0 || kn_strcmp(name, "u16") == 0 || kn_strcmp(name, "u32") == 0 ||
           kn_strcmp(name, "u64") == 0 || kn_strcmp(name, "isize") == 0 || kn_strcmp(name, "usize") == 0 ||
           kn_strcmp(name, "string") == 0 || kn_strcmp(name, "any") == 0;
}

static int64_t sema_target_os_value(const Sema *s)
{
    return s ? s->target_os : KN_INFO_OS_UNKNOWN;
}

static int64_t sema_target_arch_value(const Sema *s)
{
    return s ? s->target_arch : KN_INFO_ARCH_UNKNOWN;
}

static int64_t sema_target_env_value(const Sema *s)
{
    return s ? s->target_env : KN_INFO_ENV_UNKNOWN;
}

static int64_t sema_target_pointer_bits_value(const Sema *s)
{
    return s ? s->target_pointer_bits : 0;
}

static const char *sema_target_path_separator(const Sema *s)
{
    return (s && s->target_path_separator) ? s->target_path_separator : "/";
}

static const char *sema_target_new_line(const Sema *s)
{
    return (s && s->target_new_line) ? s->target_new_line : "\n";
}

static const char *sema_target_exe_suffix(const Sema *s)
{
    return (s && s->target_exe_suffix) ? s->target_exe_suffix : "";
}

static const char *sema_target_object_suffix(const Sema *s)
{
    return (s && s->target_object_suffix) ? s->target_object_suffix : ".o";
}

static const char *sema_target_dynamic_library_suffix(const Sema *s)
{
    return (s && s->target_dynamic_library_suffix) ? s->target_dynamic_library_suffix : ".so";
}

static const char *sema_target_static_library_suffix(const Sema *s)
{
    return (s && s->target_static_library_suffix) ? s->target_static_library_suffix : ".a";
}

static int64_t sema_host_os_value(const Sema *s)
{
    return s ? s->host_os : KN_INFO_OS_UNKNOWN;
}

static int64_t sema_host_arch_value(const Sema *s)
{
    return s ? s->host_arch : KN_INFO_ARCH_UNKNOWN;
}

static int64_t sema_host_env_value(const Sema *s)
{
    return s ? s->host_env : KN_INFO_ENV_UNKNOWN;
}

static int64_t sema_host_pointer_bits_value(const Sema *s)
{
    return s ? s->host_pointer_bits : 0;
}

static const char *sema_host_path_separator(const Sema *s)
{
    return (s && s->host_path_separator) ? s->host_path_separator : "/";
}

static const char *sema_host_new_line(const Sema *s)
{
    return (s && s->host_new_line) ? s->host_new_line : "\n";
}

static const char *sema_host_exe_suffix(const Sema *s)
{
    return (s && s->host_exe_suffix) ? s->host_exe_suffix : "";
}

static const char *sema_host_object_suffix(const Sema *s)
{
    return (s && s->host_object_suffix) ? s->host_object_suffix : ".o";
}

static const char *sema_host_dynamic_library_suffix(const Sema *s)
{
    return (s && s->host_dynamic_library_suffix) ? s->host_dynamic_library_suffix : ".so";
}

static const char *sema_host_static_library_suffix(const Sema *s)
{
    return (s && s->host_static_library_suffix) ? s->host_static_library_suffix : ".a";
}

static bool eval_const_expr(Sema *s, Expr *e, int64_t *out)
{
    if (!e || !out) return false;
    if (!sema_enter_const_eval(s, e))
        return false;
    bool ok = eval_const_expr_impl(s, e, out);
    sema_leave_const_eval(s);
    return ok;
}

static bool eval_const_expr_impl(Sema *s, Expr *e, int64_t *out)
{
    if (!e || !out) return false;
    switch (e->kind)
    {
    case EXPR_INT:
        *out = e->v.int_val;
        return true;
    case EXPR_CHAR:
        *out = e->v.int_val;
        return true;
    case EXPR_BOOL:
        *out = e->v.int_val ? 1 : 0;
        return true;
    case EXPR_UNARY:
    {
        int64_t v = 0;
        if (!eval_const_expr(s, e->v.unary.expr, &v)) return false;
        if (e->v.unary.op == TOK_MINUS) { *out = -v; return true; }
        if (e->v.unary.op == TOK_NOT) { *out = !v; return true; }
        return false;
    }
    case EXPR_BINARY:
    {
        int64_t l = 0, r = 0;
        if (!eval_const_expr(s, e->v.binary.left, &l)) return false;
        if (!eval_const_expr(s, e->v.binary.right, &r)) return false;
        switch ((TokenType)e->v.binary.op)
        {
        case TOK_PLUS: *out = l + r; return true;
        case TOK_MINUS: *out = l - r; return true;
        case TOK_STAR: *out = l * r; return true;
        case TOK_SLASH: if (r == 0) return false; *out = l / r; return true;
        case TOK_PERCENT: if (r == 0) return false; *out = l % r; return true;
        case TOK_EQ: *out = (l == r); return true;
        case TOK_NE: *out = (l != r); return true;
        case TOK_LT: *out = (l < r); return true;
        case TOK_LE: *out = (l <= r); return true;
        case TOK_GT: *out = (l > r); return true;
        case TOK_GE: *out = (l >= r); return true;
        case TOK_ANDAND: *out = (l && r); return true;
        case TOK_OROR: *out = (l || r); return true;
        case TOK_AMP: *out = (l & r); return true;
        case TOK_BITOR: *out = (l | r); return true;
        case TOK_XOR: *out = (l ^ r); return true;
        case TOK_SHL: *out = (l << r); return true;
        case TOK_SHR: *out = (l >> r); return true;
        default: return false;
        }
    }
    default:
        return false;
    }
}

static bool method_is_virtual(const Method *m)
{
    if (!m) return false;
    return m->is_virtual || m->is_override || m->is_abstract;
}

static bool params_equal(const ParamList *a, const ParamList *b)
{
    if (a->count != b->count) return false;
    for (int i = 0; i < a->count; i++)
    {
        if (!type_equal(a->items[i].type, b->items[i].type))
            return false;
    }
    return true;
}

static bool method_sig_equal(const Method *a, const Method *b)
{
    if (!a || !b) return false;
    if (a->is_static != b->is_static) return false;
    if (kn_strcmp(a->name, b->name) != 0) return false;
    if (!type_equal(a->ret_type, b->ret_type)) return false;
    return params_equal(&a->params, &b->params);
}

static bool funcs_share_visible_name(const Func *a, const Func *b)
{
    if (!a || !b) return false;
    if (a->unit || b->unit)
    {
        if (!a->unit || !b->unit)
            return false;
        if (kn_strcmp(a->unit, b->unit) != 0)
            return false;
    }
    return kn_strcmp(a->name, b->name) == 0;
}

static bool methods_share_visible_name(const Method *a, const Method *b)
{
    if (!a || !b) return false;
    return a->is_static == b->is_static && kn_strcmp(a->name, b->name) == 0;
}

static bool funcs_can_overload(const Func *a, const Func *b)
{
    if (!funcs_share_visible_name(a, b))
        return false;
    return a->is_overload && b->is_overload;
}

static bool methods_can_overload(const Method *a, const Method *b)
{
    if (!methods_share_visible_name(a, b))
        return false;
    return a->is_overload && b->is_overload;
}

static VarSym *scope_find(Scope *s, const char *name)
{
    for (Scope *c = s; c; c = c->parent)
    {
        VarSym *v = c->vars;
        while (v)
        {
            if (kn_strcmp(v->name, name) == 0) return v;
            v = v->next;
        }
    }
    return 0;
}

static void scope_add_ex(Sema *s, Scope *sc, const char *name, Type type, int is_const,
                         int line, int col, Expr *origin, int is_param, const NameList *package_fields)
{
    if (sc)
    {
        for (VarSym *v = sc->vars; v; v = v->next)
        {
            if (kn_strcmp(v->name, name) == 0)
                sema_error(s, line, col, (int)kn_strlen(name), "Duplicate Symbol", "Variable already defined in this scope");
        }
    }

    VarSym *v = (VarSym *)kn_malloc(sizeof(VarSym));
    if (!v) kn_die("out of memory");
    v->name = name;
    v->type = type;
    v->async_result_type = is_async_task_type(type) && type.sub ? *type.sub :
        (origin && origin->async_result_type.kind != TY_UNKNOWN)
        ? origin->async_result_type
        : type_make(TY_UNKNOWN);
    v->is_const = is_const;
    v->origin = origin;
    v->used = 0;
    v->is_param = is_param ? 1 : 0;
    v->line = line;
    v->col = col;
    v->src = s ? s->src : 0;
    if (package_fields)
        v->package_fields = clone_namelist(package_fields);
    else
        kn_memset(&v->package_fields, 0, sizeof(v->package_fields));
    v->next = sc->vars;
    sc->vars = v;
}

static void scope_add(Sema *s, Scope *sc, const char *name, Type type, int is_const, int line, int col, Expr *origin)
{
    scope_add_ex(s, sc, name, type, is_const, line, col, origin, 0, 0);
}

static void scope_add_package(Sema *s, Scope *sc, const char *name, Type type, int is_const,
                              int line, int col, Expr *origin, const NameList *package_fields)
{
    scope_add_ex(s, sc, name, type, is_const, line, col, origin, 0, package_fields);
}

static void scope_add_param(Sema *s, Scope *sc, const char *name, Type type, int line, int col)
{
    scope_add_ex(s, sc, name, type, 0, line, col, 0, 1, 0);
}

static void warn_unused_scope(Sema *s, Scope *sc)
{
    if (!s || !sc)
        return;
    for (VarSym *v = sc->vars; v; v = v->next)
        sema_warn_unused_var(s, v);
}

static void functable_index(FuncTable *t, int i)
{
    Func *f = t->items[i];
    funcindex_add(&t->names, f->name, i);
    funcindex_add(&t->symbols, f->qname ? f->qname : f->name, i);
}

static void functable_reserve(FuncTable *t, int count)
{
    if (count <= t->cap) return;
    int capacity = funcindex_capacity(count);
    t->items = (Func **)kn_realloc(t->items, sizeof(Func *) * (size_t)capacity);
    if (!t->items) kn_die("out of memory");
    funcindex_resize(&t->names, capacity);
    funcindex_resize(&t->symbols, capacity);
    t->cap = capacity;
    for (int i = 0; i < t->count; i++)
        functable_index(t, i);
}

static void functable_add(FuncTable *t, Func *f)
{
    functable_reserve(t, t->count + 1);
    t->items[t->count] = f;
    functable_index(t, t->count);
    t->count++;
}

static Func *functable_find(FuncTable *t, const char *name)
{
    int i = funcindex_first(&t->symbols, name);
    return i >= 0 ? t->items[i] : 0;
}

static Func *functable_find_by_name_in_unit(FuncTable *t, const char *name, const char *unit)
{
    if (!t || !unit) return 0;
    for (int i = funcindex_first(&t->names, name); i >= 0; i = t->names.next[i])
    {
        Func *f = t->items[i];
        if (f->unit && kn_strcmp(f->unit, unit) == 0) return f;
    }
    return 0;
}

static Func *functable_find_by_name_without_unit(FuncTable *t, const char *name)
{
    if (!t) return 0;
    Func *best = 0;
    for (int i = funcindex_first(&t->names, name); i >= 0; i = t->names.next[i])
    {
        Func *f = t->items[i];
        if (f->unit && f->unit[0]) continue;
        if (best) return 0;
        best = f;
    }
    return best;
}

static Func *functable_find_visible_qualified(FuncTable *t, Sema *s, const char *name)
{
    if (!t || !s || !name || !qname_has_dot(name)) return 0;

    {
        const char *expanded = expand_alias_qualified_name(s, name);
        if (expanded != name)
            return functable_find(t, expand_imported_symbol_qualified_name(s, expanded));
        name = expand_imported_symbol_qualified_name(s, name);
    }

    {
        Func *fn = functable_find(t, name);
        if (!fn || !fn->unit)
            return 0;
        return (module_accessible_by_namespace(s, fn->unit) ||
                import_has_module_symbol(s, fn->unit, fn->name)) ? fn : 0;
    }
}

static const char *find_required_namespace_module_for_func(Sema *s, const char *name)
{
    if (!s || !s->imports || !name || qname_has_dot(name)) return 0;
    for (int i = 0; i < s->imports->count; i++)
    {
        ImportMap *m = &s->imports->items[i];
        if (!import_in_current_unit(s, m))
            continue;
        if (m->kind != IMPORT_OPEN || !m->module) continue;
        if (functable_find_by_name_in_unit(&s->funcs, name, m->module))
            return m->module;
    }
    return 0;
}

typedef struct
{
    const Func *tmpl;
    Type *types;
    int count;
} TypeSubst;

static void genericinst_add(GenericInstTable *t, GenericInst s)
{
    if (t->count + 1 > t->cap)
    {
        int new_cap = t->cap ? t->cap * 2 : 16;
        GenericInst *n = (GenericInst *)kn_malloc(sizeof(GenericInst) * (size_t)new_cap);
        if (t->items)
        {
            kn_memcpy(n, t->items, sizeof(GenericInst) * (size_t)t->count);
            kn_free(t->items);
        }
        t->items = n;
        t->cap = new_cap;
        funcindex_resize(&t->index, new_cap);
        for (int i = 0; i < t->count; ++i)
            funcindex_add(&t->index, t->items[i].key, i);
    }
    funcindex_add(&t->index, s.key, t->count);
    t->items[t->count++] = s;
}

static GenericInst *genericinst_find(GenericInstTable *t, const char *key)
{
    if (!t || !key) return 0;
    int i = funcindex_first(&t->index, key);
    return i < 0 ? 0 : &t->items[i];
}

static const char *dup_cstr(const char *s)
{
    if (!s) return "";
    size_t n = kn_strlen(s);
    char *out = (char *)kn_malloc(n + 1);
    if (!out) kn_die("out of memory");
    kn_memcpy(out, s, n);
    out[n] = 0;
    return out;
}

static int type_param_index(const Func *f, const char *name)
{
    if (!f || !name || !f->type_params) return -1;
    for (int i = 0; i < f->type_param_count; i++)
    {
        if (f->type_params[i] && kn_strcmp(f->type_params[i], name) == 0)
            return i;
    }
    return -1;
}

/* Bind the declared parts once, leaving type parameters for the caller's substitution. */
static void validate_template_type(Sema *s, Type *t, int line, int col, int allow_void)
{
    if (t && t->callable && t->sub)
    {
        validate_template_type(s, t->sub, line, col, 1);
        for (int i = 0; i < t->package_count; ++i)
            validate_template_type(s, &t->package_elems[i], line, col, 0);
        return;
    }
    if (t->kind == TY_ARRAY)
    {
        resolve_array_len_expr(s, t, line, col);
        Type elem = type_immediate_elem(*t);
        validate_template_type(s, &elem, line, col, 0);
        type_set_array_elem(t, elem);
        return;
    }
    if (t->kind == TY_PACKAGE && t->package_count > 0)
    {
        for (int i = 0; i < t->package_count; i++)
            validate_template_type(s, &t->package_elems[i], line, col, 0);
        return;
    }
    if (is_async_task_type(*t) && t->sub)
    {
        validate_template_type(s, t->sub, line, col, 1);
        return;
    }
    if ((t->kind == TY_CLASS || (t->kind == TY_PTR && t->elem == TY_CLASS)) &&
        type_param_index(s->current, t->name) >= 0)
        return;
    validate_type_ref(s, t, line, col, allow_void);
}

static void append_char(char *buf, size_t cap, size_t *off, char c)
{
    if (!buf || !off || *off + 1 >= cap) return;
    buf[(*off)++] = c;
    buf[*off] = 0;
}

static void append_i64_dec(char *buf, size_t cap, size_t *off, int64_t v)
{
    char tmp[32];
    int n = 0;
    if (v == 0)
    {
        tmp[n++] = '0';
    }
    else
    {
        int64_t x = v;
        if (x < 0) x = -x;
        while (x && n < (int)sizeof(tmp))
        {
            tmp[n++] = (char)('0' + (x % 10));
            x /= 10;
        }
        if (v < 0 && n < (int)sizeof(tmp))
            tmp[n++] = '-';
    }
    for (int i = n - 1; i >= 0; i--)
        append_char(buf, cap, off, tmp[i]);
}

static void append_sanitized(char *buf, size_t cap, size_t *off, const char *s)
{
    if (!s) return;
    for (const char *p = s; *p; p++)
    {
        char c = *p;
        bool ok = (c >= 'a' && c <= 'z') ||
                  (c >= 'A' && c <= 'Z') ||
                  (c >= '0' && c <= '9');
        if (ok) append_char(buf, cap, off, c);
        else {
            static const char digits[] = "0123456789abcdef";
            append_char(buf, cap, off, '_');
            append_char(buf, cap, off, digits[(unsigned char)c >> 4]);
            append_char(buf, cap, off, digits[(unsigned char)c & 15]);
        }
    }
}

static void append_type_mangle(char *buf, size_t cap, size_t *off, Type t)
{
    if (t.nullable) kn_append(buf, cap, off, "Nullable_");
    if (t.callable && t.sub)
    {
        kn_append(buf, cap, off, "Fn_");
        append_type_mangle(buf, cap, off, *t.sub);
        for (int i = 0; i < t.package_count; ++i)
        {
            kn_append(buf, cap, off, "_");
            append_type_mangle(buf, cap, off, t.package_elems[i]);
        }
        kn_append(buf, cap, off, "_end");
        return;
    }
    switch (t.kind)
    {
    case TY_VOID: kn_append(buf, cap, off, "void"); return;
    case TY_BOOL: kn_append(buf, cap, off, "bool"); return;
    case TY_BYTE: kn_append(buf, cap, off, "byte"); return;
    case TY_CHAR: kn_append(buf, cap, off, "char"); return;
    case TY_INT: kn_append(buf, cap, off, "int"); return;
    case TY_FLOAT: kn_append(buf, cap, off, "float"); return;
    case TY_F16: kn_append(buf, cap, off, "f16"); return;
    case TY_F32: kn_append(buf, cap, off, "f32"); return;
    case TY_F64: kn_append(buf, cap, off, "f64"); return;
    case TY_F128: kn_append(buf, cap, off, "f128"); return;
    case TY_I8: kn_append(buf, cap, off, "i8"); return;
    case TY_I16: kn_append(buf, cap, off, "i16"); return;
    case TY_I32: kn_append(buf, cap, off, "i32"); return;
    case TY_I64: kn_append(buf, cap, off, "i64"); return;
    case TY_U8: kn_append(buf, cap, off, "u8"); return;
    case TY_U16: kn_append(buf, cap, off, "u16"); return;
    case TY_U32: kn_append(buf, cap, off, "u32"); return;
    case TY_U64: kn_append(buf, cap, off, "u64"); return;
    case TY_ISIZE: kn_append(buf, cap, off, "isize"); return;
    case TY_USIZE: kn_append(buf, cap, off, "usize"); return;
    case TY_STRING: kn_append(buf, cap, off, "string"); return;
    case TY_ANY: kn_append(buf, cap, off, "any"); return;
    case TY_NULL: kn_append(buf, cap, off, "null"); return;
    case TY_CLASS:
        kn_append(buf, cap, off, "c_");
        append_sanitized(buf, cap, off, t.name);
        if (is_async_task_type(t) && t.sub)
        {
            append_char(buf, cap, off, '$');
            append_type_mangle(buf, cap, off, *t.sub);
        }
        return;
    case TY_STRUCT:
        kn_append(buf, cap, off, "s_");
        append_sanitized(buf, cap, off, t.name);
        return;
    case TY_ENUM:
        kn_append(buf, cap, off, "e_");
        append_sanitized(buf, cap, off, t.name);
        return;
    case TY_PTR:
    {
        kn_append(buf, cap, off, "p");
        append_i64_dec(buf, cap, off, (int64_t)(t.ptr_depth > 0 ? t.ptr_depth : 1));
        append_char(buf, cap, off, '_');
        Type base = type_make(t.elem);
        base.name = t.name;
        append_type_mangle(buf, cap, off, base);
        return;
    }
    case TY_ARRAY:
    {
        kn_append(buf, cap, off, "arr");
        append_i64_dec(buf, cap, off, t.array_len);
        append_char(buf, cap, off, '_');
        Type base = type_immediate_elem(t);
        append_type_mangle(buf, cap, off, base);
        return;
    }
    case TY_PACKAGE:
        kn_append(buf, cap, off, "pkg");
        append_i64_dec(buf, cap, off, t.package_count);
        for (int i = 0; i < t.package_count; i++)
        {
            append_char(buf, cap, off, '_');
            append_type_mangle(buf, cap, off, t.package_elems[i]);
        }
        return;
    default:
        kn_append(buf, cap, off, "unknown");
        return;
    }
}

static const char *generic_instance_key(const Func *tmpl, Type *args, int arg_count)
{
    char buf[1024];
    size_t off = 0;
    buf[0] = 0;
    kn_append(buf, sizeof(buf), &off, tmpl && tmpl->qname ? tmpl->qname : (tmpl ? tmpl->name : ""));
    for (int i = 0; i < arg_count; i++)
    {
        append_char(buf, sizeof(buf), &off, '|');
        append_type_mangle(buf, sizeof(buf), &off, args[i]);
    }
    // The generated qname also appends "$g". Never reuse a truncated key.
    return off >= sizeof(buf) - 3 ? 0 : dup_cstr(buf);
}

static const char *generic_instance_name(const Func *tmpl, Type *args, int arg_count)
{
    char buf[1024];
    size_t off = 0;
    buf[0] = 0;
    kn_append(buf, sizeof(buf), &off, tmpl && tmpl->name ? tmpl->name : "fn");
    kn_append(buf, sizeof(buf), &off, "$g");
    for (int i = 0; i < arg_count; i++)
    {
        append_char(buf, sizeof(buf), &off, '$');
        append_type_mangle(buf, sizeof(buf), &off, args[i]);
    }
    return dup_cstr(buf);
}

static const char *generic_instance_qname(const Func *tmpl, Type *args, int arg_count)
{
    char buf[1024];
    size_t off = 0;
    buf[0] = 0;
    kn_append(buf, sizeof(buf), &off, tmpl && tmpl->qname ? tmpl->qname : (tmpl ? tmpl->name : "fn"));
    kn_append(buf, sizeof(buf), &off, "$g");
    for (int i = 0; i < arg_count; i++)
    {
        append_char(buf, sizeof(buf), &off, '$');
        append_type_mangle(buf, sizeof(buf), &off, args[i]);
    }
    return dup_cstr(buf);
}

static Type subst_type(const TypeSubst *subst, Type t)
{
    if (t.callable && t.sub)
    {
        Type result = type_clone(t);
        *result.sub = subst_type(subst, *t.sub);
        for (int i = 0; i < t.package_count; ++i)
            result.package_elems[i] = subst_type(subst, t.package_elems[i]);
        return result;
    }
    if (!subst || !subst->tmpl || subst->count <= 0)
        return t;

    if (t.kind == TY_CLASS && t.name)
    {
        if (is_async_task_type(t) && t.sub)
            return type_task_of(subst_type(subst, *t.sub));
        int idx = type_param_index(subst->tmpl, t.name);
        if (idx >= 0 && idx < subst->count)
        {
            Type value = subst->types[idx];
            if (t.nullable) value.nullable = 1;
            return value;
        }
        return t;
    }
    if (t.kind == TY_PTR && t.elem == TY_CLASS && t.name)
    {
        int idx = type_param_index(subst->tmpl, t.name);
        if (idx >= 0 && idx < subst->count)
        {
            Type at = subst->types[idx];
            int add_depth = t.ptr_depth > 0 ? t.ptr_depth : 1;
            if (at.kind == TY_PTR)
            {
                at.ptr_depth += add_depth;
                return at;
            }
            Type out = type_ptr(at.kind);
            out.ptr_depth = add_depth;
            if (at.kind == TY_CLASS || at.kind == TY_STRUCT || at.kind == TY_ENUM)
                out.name = at.name;
            return out;
        }
    }
    if (t.kind == TY_ARRAY && t.elem == TY_CLASS && t.name)
    {
        Type elem = subst_type(subst, type_immediate_elem(t));
        Type out = type_array_of(elem, t.array_len);
        out.array_len_expr = t.array_len_expr;
        return out;
    }
    if (t.kind == TY_ARRAY)
    {
        Type elem = subst_type(subst, type_immediate_elem(t));
        Type out = type_array_of(elem, t.array_len);
        out.array_len_expr = t.array_len_expr;
        return out;
    }
    if (t.kind == TY_PACKAGE && t.package_count > 0)
    {
        Type *items = (Type *)kn_malloc(sizeof(Type) * (size_t)t.package_count);
        if (!items)
            return t;
        for (int i = 0; i < t.package_count; i++)
            items[i] = subst_type(subst, t.package_elems[i]);
        return type_package_of(items, t.package_count);
    }
    return t;
}

static Expr *clone_expr_subst(const Expr *e, const TypeSubst *subst);
static Stmt *clone_stmt_subst(const Stmt *st, const TypeSubst *subst);

static TypeList clone_typelist_subst(const TypeList *src, const TypeSubst *subst)
{
    TypeList out;
    kn_memset(&out, 0, sizeof(out));
    if (!src) return out;
    for (int i = 0; i < src->count; i++)
        typelist_push(&out, subst_type(subst, src->items[i]));
    return out;
}

static ExprList clone_exprlist_subst(const ExprList *src, const TypeSubst *subst)
{
    ExprList out;
    kn_memset(&out, 0, sizeof(out));
    if (!src) return out;
    for (int i = 0; i < src->count; i++)
        exprlist_push(&out, clone_expr_subst(src->items[i], subst));
    if (src->evaluation_order)
    {
        out.evaluation_order = (int *)kn_malloc(sizeof(int) * (size_t)src->count);
        for (int i = 0; i < src->count; i++) out.evaluation_order[i] = src->evaluation_order[i];
    }
    return out;
}

static NameList clone_namelist(const NameList *src)
{
    NameList out;
    kn_memset(&out, 0, sizeof(out));
    if (!src) return out;
    for (int i = 0; i < src->count; i++)
        namelist_push(&out, src->items[i]);
    return out;
}

static ParamList clone_paramlist_subst(const ParamList *src, const TypeSubst *subst)
{
    ParamList out;
    kn_memset(&out, 0, sizeof(out));
    if (!src) return out;
    for (int i = 0; i < src->count; i++)
    {
        Param p = src->items[i];
        p.type = subst_type(subst, p.type);
        p.default_value = clone_expr_subst(p.default_value, subst);
        paramlist_push(&out, p);
    }
    return out;
}

static BlockRecordList clone_block_records(const BlockRecordList *src)
{
    BlockRecordList out;
    kn_memset(&out, 0, sizeof(out));
    if (!src) return out;
    for (int i = 0; i < src->count; i++)
        blockrecordlist_push(&out, src->items[i]);
    return out;
}

static ExprSwitchCaseList clone_exprswitchcaselist_subst(const ExprSwitchCaseList *src, const TypeSubst *subst)
{
    ExprSwitchCaseList out;
    kn_memset(&out, 0, sizeof(out));
    if (!src) return out;
    for (int i = 0; i < src->count; i++)
    {
        ExprSwitchCase c = src->items[i];
        c.match = clone_expr_subst(c.match, subst);
        c.body = clone_expr_subst(c.body, subst);
        exprswitchcaselist_push(&out, c);
    }
    return out;
}

static StmtSwitchCaseList clone_stmtswitchcaselist_subst(const StmtSwitchCaseList *src, const TypeSubst *subst)
{
    StmtSwitchCaseList out;
    kn_memset(&out, 0, sizeof(out));
    if (!src) return out;
    for (int i = 0; i < src->count; i++)
    {
        StmtSwitchCase c = src->items[i];
        c.match = clone_expr_subst(c.match, subst);
        c.body = clone_stmt_subst(c.body, subst);
        stmtswitchcaselist_push(&out, c);
    }
    return out;
}

static Expr *clone_expr_subst(const Expr *e, const TypeSubst *subst)
{
    if (!e) return 0;
    Expr *n = new_expr(e->kind, e->line, e->col);
    n->type = subst_type(subst, e->type);
    n->is_expansion = e->is_expansion;
    n->foreach_length = e->foreach_length;
    n->character_prefix = e->character_prefix;
    n->typed_default = e->typed_default;
    n->null_safe = e->null_safe;
    n->coalesce = e->coalesce;
    n->unit_global = e->unit_global;
    n->async_result_type = subst_type(subst, e->async_result_type);
    n->resolved_call = e->resolved_call;
    n->resolved_binary = e->resolved_binary; // includes target-width integer_bits
    n->resolved_binary.lhs_coercion = subst_type(subst, e->resolved_binary.lhs_coercion);
    n->resolved_binary.rhs_coercion = subst_type(subst, e->resolved_binary.rhs_coercion);
    switch (e->kind)
    {
    case EXPR_INT:
        n->v.int_val = e->v.int_val;
        break;
    case EXPR_CHAR:
        n->v.int_val = e->v.int_val;
        break;
    case EXPR_FLOAT:
        n->v.float_val = e->v.float_val;
        break;
    case EXPR_BOOL:
        n->v.int_val = e->v.int_val;
        break;
    case EXPR_DEFAULT:
    case EXPR_NULL:
        break;
    case EXPR_CHARACTERS:
    case EXPR_STRING:
        n->v.str_val.ptr = e->v.str_val.ptr;
        n->v.str_val.len = e->v.str_val.len;
        break;
    case EXPR_VAR:
        n->v.var.name = e->v.var.name;
        break;
    case EXPR_CALL:
        n->v.call.name = e->v.call.name;
        n->v.call.args = clone_exprlist_subst(&e->v.call.args, subst);
        n->v.call.arg_names = clone_namelist(&e->v.call.arg_names);
        n->v.call.builtin_id = e->v.call.builtin_id;
        n->v.call.type_args = clone_typelist_subst(&e->v.call.type_args, subst);
        break;
    case EXPR_MEMBER_CALL:
        n->v.member_call.recv = clone_expr_subst(e->v.member_call.recv, subst);
        n->v.member_call.name = e->v.member_call.name;
        n->v.member_call.args = clone_exprlist_subst(&e->v.member_call.args, subst);
        n->v.member_call.arg_names = clone_namelist(&e->v.member_call.arg_names);
        n->v.member_call.builtin_id = e->v.member_call.builtin_id;
        n->v.member_call.type_args = clone_typelist_subst(&e->v.member_call.type_args, subst);
        n->v.member_call.is_static = e->v.member_call.is_static;
        n->v.member_call.static_type = e->v.member_call.static_type;
        n->v.member_call.method_index = e->v.member_call.method_index;
        n->v.member_call.method_owner = e->v.member_call.method_owner;
        n->v.member_call.is_qual_call = e->v.member_call.is_qual_call;
        n->v.member_call.qual_name = e->v.member_call.qual_name;
        n->v.member_call.is_property_compound = e->v.member_call.is_property_compound;
        break;
    case EXPR_INVOKE:
        n->v.invoke.callee = clone_expr_subst(e->v.invoke.callee, subst);
        n->v.invoke.args = clone_exprlist_subst(&e->v.invoke.args, subst);
        n->v.invoke.arg_names = clone_namelist(&e->v.invoke.arg_names);
        break;
    case EXPR_BINARY:
        n->v.binary.op = e->v.binary.op;
        n->v.binary.left = clone_expr_subst(e->v.binary.left, subst);
        n->v.binary.right = clone_expr_subst(e->v.binary.right, subst);
        break;
    case EXPR_AWAIT:
        n->v.await_expr.expr = clone_expr_subst(e->v.await_expr.expr, subst);
        break;
    case EXPR_UNARY:
        n->v.unary.op = e->v.unary.op;
        n->v.unary.expr = clone_expr_subst(e->v.unary.expr, subst);
        n->v.unary.is_postfix = e->v.unary.is_postfix;
        break;
    case EXPR_ARRAY:
        n->v.array.items = clone_exprlist_subst(&e->v.array.items, subst);
        n->v.array.variadic_pack = e->v.array.variadic_pack;
        n->v.array.has_expansion = e->v.array.has_expansion;
        break;
    case EXPR_PACKAGE:
        n->v.package.items = clone_exprlist_subst(&e->v.package.items, subst);
        break;
    case EXPR_DICT:
        n->v.dict.keys = clone_exprlist_subst(&e->v.dict.keys, subst);
        n->v.dict.values = clone_exprlist_subst(&e->v.dict.values, subst);
        break;
    case EXPR_ASSIGN:
        n->v.assign.target = clone_expr_subst(e->v.assign.target, subst);
        n->v.assign.value = clone_expr_subst(e->v.assign.value, subst);
        n->v.assign.is_compound = e->v.assign.is_compound;
        break;
    case EXPR_IF:
        n->v.if_expr.cond = clone_expr_subst(e->v.if_expr.cond, subst);
        n->v.if_expr.then_expr = clone_expr_subst(e->v.if_expr.then_expr, subst);
        n->v.if_expr.else_expr = clone_expr_subst(e->v.if_expr.else_expr, subst);
        break;
    case EXPR_SWITCH:
        n->v.switch_expr.value = clone_expr_subst(e->v.switch_expr.value, subst);
        n->v.switch_expr.cases = clone_exprswitchcaselist_subst(&e->v.switch_expr.cases, subst);
        break;
    case EXPR_IS:
        n->v.is_expr.expr = clone_expr_subst(e->v.is_expr.expr, subst);
        n->v.is_expr.target = subst_type(subst, e->v.is_expr.target);
        break;
    case EXPR_MEMBER:
        n->v.member.recv = clone_expr_subst(e->v.member.recv, subst);
        n->v.member.name = e->v.member.name;
        n->v.member.is_static = e->v.member.is_static;
        n->v.member.static_type = e->v.member.static_type;
        n->v.member.field_index = e->v.member.field_index;
        n->v.member.field_owner = e->v.member.field_owner;
        n->v.member.is_enum_const = e->v.member.is_enum_const;
        n->v.member.enum_value = e->v.member.enum_value;
        n->v.member.enum_type = e->v.member.enum_type;
        break;
    case EXPR_INDEX:
        n->v.index.recv = clone_expr_subst(e->v.index.recv, subst);
        n->v.index.index = clone_expr_subst(e->v.index.index, subst);
        n->v.index.package_index = e->v.index.package_index;
        n->v.index.foreach_item = e->v.index.foreach_item;
        break;
    case EXPR_THIS:
    case EXPR_BASE:
        break;
    case EXPR_NEW:
    {
        if (e->v.new_expr.array_element)
        {
            n->v.new_expr.array_element = (Type *)kn_malloc(sizeof(Type));
            *n->v.new_expr.array_element = subst_type(subst, *e->v.new_expr.array_element);
        }
        else
        {
            Type cname = subst_type(subst, type_class(e->v.new_expr.class_name));
            n->v.new_expr.class_name = cname.name ? cname.name : e->v.new_expr.class_name;
        }
        n->v.new_expr.args = clone_exprlist_subst(&e->v.new_expr.args, subst);
        n->v.new_expr.arg_names = clone_namelist(&e->v.new_expr.arg_names);
        n->v.new_expr.ctor_index = e->v.new_expr.ctor_index;
        break;
    }
    case EXPR_CAST:
        n->v.cast.type = subst_type(subst, e->v.cast.type);
        n->v.cast.expr = clone_expr_subst(e->v.cast.expr, subst);
        n->v.cast.custom_method_index = e->v.cast.custom_method_index;
        n->v.cast.custom_method_owner = e->v.cast.custom_method_owner;
        break;
    case EXPR_FUNC_REF:
        n->v.func_ref.qname = e->v.func_ref.qname;
        n->v.func_ref.builtin_id = e->v.func_ref.builtin_id;
        n->v.func_ref.type_args = clone_typelist_subst(&e->v.func_ref.type_args, subst);
        break;
    case EXPR_ANON_FUNC:
        n->v.anon_func.ret_type = subst_type(subst, e->v.anon_func.ret_type);
        n->v.anon_func.params = 0;
        n->v.anon_func.param_count = 0;
        n->v.anon_func.param_cap = 0;
        for (int i = 0; i < e->v.anon_func.param_count; i++)
        {
            Param p = e->v.anon_func.params[i];
            p.type = subst_type(subst, p.type);
            p.default_value = clone_expr_subst(p.default_value, subst);
            if (n->v.anon_func.param_count + 1 > n->v.anon_func.param_cap)
            {
                int new_cap = n->v.anon_func.param_cap ? n->v.anon_func.param_cap * 2 : 4;
                Param *arr = (Param *)kn_malloc(sizeof(Param) * (size_t)new_cap);
                if (n->v.anon_func.params)
                {
                    kn_memcpy(arr, n->v.anon_func.params, sizeof(Param) * (size_t)n->v.anon_func.param_count);
                    kn_free(n->v.anon_func.params);
                }
                n->v.anon_func.params = arr;
                n->v.anon_func.param_cap = new_cap;
            }
            n->v.anon_func.params[n->v.anon_func.param_count++] = p;
        }
        n->v.anon_func.body = clone_stmt_subst(e->v.anon_func.body, subst);
        n->v.anon_func.safety = e->v.anon_func.safety;
        n->v.anon_func.debug_name = e->v.anon_func.debug_name;
        n->v.anon_func.qname = e->v.anon_func.qname;
        n->v.anon_func.id = e->v.anon_func.id;
        break;
    case EXPR_BLOCK_LITERAL:
        n->v.block_lit.safety = e->v.block_lit.safety;
        n->v.block_lit.body = clone_stmt_subst(e->v.block_lit.body, subst);
        n->v.block_lit.records = clone_block_records(&e->v.block_lit.records);
        n->v.block_lit.debug_name = e->v.block_lit.debug_name;
        n->v.block_lit.id = e->v.block_lit.id;
        break;
    default:
        break;
    }
    return n;
}

static Stmt *clone_stmt_subst(const Stmt *st, const TypeSubst *subst)
{
    if (!st) return 0;
    Stmt *n = new_stmt(st->kind, st->line, st->col);
    switch (st->kind)
    {
    case ST_BLOCK:
        for (int i = 0; i < st->v.block.stmts.count; i++)
            stmtlist_push(&n->v.block.stmts, clone_stmt_subst(st->v.block.stmts.items[i], subst));
        break;
    case ST_VAR:
        n->v.var.type = subst_type(subst, st->v.var.type);
        n->v.var.name = st->v.var.name;
        n->v.var.name_line = st->v.var.name_line;
        n->v.var.name_col = st->v.var.name_col;
        n->v.var.package_fields = clone_namelist(&st->v.var.package_fields);
        n->v.var.init = clone_expr_subst(st->v.var.init, subst);
        n->v.var.is_const = st->v.var.is_const;
        n->v.var.src = st->v.var.src;
        n->v.var.unit = st->v.var.unit;
        break;
    case ST_ASSIGN:
        n->v.assign.name = st->v.assign.name;
        n->v.assign.value = clone_expr_subst(st->v.assign.value, subst);
        break;
    case ST_EXPR:
        n->v.expr.expr = clone_expr_subst(st->v.expr.expr, subst);
        break;
    case ST_IF:
        n->v.ifs.cond = clone_expr_subst(st->v.ifs.cond, subst);
        n->v.ifs.then_s = clone_stmt_subst(st->v.ifs.then_s, subst);
        n->v.ifs.else_s = clone_stmt_subst(st->v.ifs.else_s, subst);
        n->v.ifs.pattern_name = st->v.ifs.pattern_name;
        n->v.ifs.pattern_line = st->v.ifs.pattern_line;
        n->v.ifs.pattern_col = st->v.ifs.pattern_col;
        n->v.ifs.is_const = st->v.ifs.is_const;
        n->v.ifs.const_value = st->v.ifs.const_value;
        break;
    case ST_SWITCH:
        n->v.switchs.value = clone_expr_subst(st->v.switchs.value, subst);
        n->v.switchs.cases = clone_stmtswitchcaselist_subst(&st->v.switchs.cases, subst);
        break;
    case ST_WHILE:
        n->v.whiles.cond = clone_expr_subst(st->v.whiles.cond, subst);
        n->v.whiles.body = clone_stmt_subst(st->v.whiles.body, subst);
        break;
    case ST_FOR:
        n->v.fors.init = clone_stmt_subst(st->v.fors.init, subst);
        n->v.fors.cond = clone_expr_subst(st->v.fors.cond, subst);
        n->v.fors.post = clone_expr_subst(st->v.fors.post, subst);
        n->v.fors.body = clone_stmt_subst(st->v.fors.body, subst);
        break;
    case ST_RETURN:
        n->v.ret.expr = clone_expr_subst(st->v.ret.expr, subst);
        break;
    case ST_TRY:
        n->v.trys.try_block = clone_stmt_subst(st->v.trys.try_block, subst);
        n->v.trys.catch_block = clone_stmt_subst(st->v.trys.catch_block, subst);
        n->v.trys.catch_type = subst_type(subst, st->v.trys.catch_type);
        n->v.trys.catch_name = st->v.trys.catch_name;
        n->v.trys.has_param = st->v.trys.has_param;
        break;
    case ST_THROW:
        n->v.throws.expr = clone_expr_subst(st->v.throws.expr, subst);
        break;
    case ST_BLOCK_RECORD:
        n->v.record.name = st->v.record.name;
        n->v.record.ip = st->v.record.ip;
        n->v.record.nested_depth = st->v.record.nested_depth;
        break;
    case ST_BLOCK_JUMP:
        n->v.jump.target = clone_expr_subst(st->v.jump.target, subst);
        break;
    case ST_BREAK:
    case ST_CONTINUE:
        break;
    default:
        break;
    }
    return n;
}

static ExprList clone_exprlist_shallow(const ExprList *src)
{
    ExprList out;
    kn_memset(&out, 0, sizeof(out));
    if (!src || src->count <= 0) return out;
    out.items = (Expr **)kn_malloc(sizeof(Expr *) * (size_t)src->count);
    if (!out.items) kn_die("out of memory");
    kn_memcpy(out.items, src->items, sizeof(Expr *) * (size_t)src->count);
    out.count = src->count;
    out.cap = src->count;
    return out;
}

static ParamList clone_paramlist_shallow(const ParamList *src)
{
    ParamList out;
    kn_memset(&out, 0, sizeof(out));
    if (!src || src->count <= 0) return out;
    out.items = (Param *)kn_malloc(sizeof(Param) * (size_t)src->count);
    if (!out.items) kn_die("out of memory");
    kn_memcpy(out.items, src->items, sizeof(Param) * (size_t)src->count);
    out.count = src->count;
    out.cap = src->count;
    return out;
}

static int bind_default_literal_type(Sema *s, Expr *e, Type expected, const char *detail)
{
    if (!e || e->kind != EXPR_DEFAULT || e->typed_default)
        return 0;
    if (expected.kind == TY_UNKNOWN || expected.kind == TY_VOID)
    {
        sema_error(s, e->line, e->col, 1, "Default Literal",
                   detail ? detail : "Default literal requires a target type");
        e->type = type_make(TY_UNKNOWN);
        return 1;
    }
    e->type = expected;
    return 1;
}

// Empty literals take their element type from the selected tail, never from a probe.
static int empty_expansion(const Expr *arg)
{
    return arg && arg->is_expansion && arg->kind == EXPR_ARRAY && !arg->v.array.items.count;
}

static int expansion_matches(Type element, Type array)
{
    if (array.kind != TY_ARRAY) return 0;
    Type item = type_immediate_elem(array);
    if (element.kind == TY_ANY) return 1;
    if (element.nullable) item.nullable = 1;
    return type_equal(element, item);
}

static int array_literal_matches_expected(Sema *s, Expr *e, Type expected)
{
    if (!e || e->kind != EXPR_ARRAY || expected.kind != TY_ARRAY)
        return 0;

    if (expected.array_len >= 0 && e->v.array.items.count > expected.array_len)
        return 0;
    Type elem = type_immediate_elem(expected);
    for (int i = 0; i < e->v.array.items.count; i++)
    {
        Expr *item = e->v.array.items.items[i];
        if (!item || (item->kind == EXPR_DEFAULT && !item->typed_default))
            continue;
        if (item->is_expansion)
        {
            if (!empty_expansion(item) && !expansion_matches(elem, item->type)) return 0;
            continue;
        }
        if (item->kind == EXPR_ARRAY && elem.kind == TY_ARRAY)
        {
            if (!array_literal_matches_expected(s, item, elem)) return 0;
            continue;
        }
        Type it;
        if (item->type.kind != TY_UNKNOWN)
            it = item->type;
        else
            it = sema_expr_with_expected(s, item, elem, "Default literal requires array element type");
        if (!type_assignable(s, elem, it))
            return 0;
    }
    return 1;
}

static Type type_unsized_array_shape(Type t)
{
    if (t.kind != TY_ARRAY)
        return t;
    Type elem = type_unsized_array_shape(type_immediate_elem(t));
    Type out = type_array_of(elem, -1);
    return out;
}

static const char *qualify_text_name(const char *unit, const char *name)
{
    if (!name) return 0;
    if (!unit || !unit[0])
        return name;
    size_t ulen = kn_strlen(unit);
    size_t nlen = kn_strlen(name);
    char *out = (char *)kn_malloc(ulen + 1 + nlen + 1);
    if (!out) kn_die("out of memory");
    kn_memcpy(out, unit, ulen);
    out[ulen] = '.';
    kn_memcpy(out + ulen + 1, name, nlen);
    out[ulen + 1 + nlen] = 0;
    return out;
}

static int call_arg_matches_param(Sema *s, Expr *arg, Type arg_type, Type param_type)
{
    if (arg && (arg->kind == EXPR_DEFAULT && !arg->typed_default))
        return param_type.kind != TY_UNKNOWN && param_type.kind != TY_VOID;
    if (arg && arg->kind == EXPR_ARRAY && param_type.kind == TY_ARRAY)
        return array_literal_matches_expected(s, arg, param_type);
    return type_assignable(s, param_type, arg_type);
}

static Type find_common_class_branch_type(Sema *s, Type lhs, Type rhs)
{
    Type out = type_make(TY_UNKNOWN);
    if (!s || lhs.kind != TY_CLASS || rhs.kind != TY_CLASS || !lhs.name || !rhs.name)
        return out;

    ClassDecl *lhs_c = find_class(s, lhs.name);
    ClassDecl *rhs_c = find_class(s, rhs.name);
    if (!lhs_c || !rhs_c)
        return out;

    for (ClassDecl *cur = lhs_c; cur; )
    {
        if (class_is_derived_from(s, rhs_c, cur))
        {
            out = type_class(class_qname(cur));
            return out;
        }
        if (!cur->base)
            break;
        cur = find_class(s, cur->base);
    }
    return out;
}

static Type merge_branch_types(Sema *s, int line, int col, Expr *lhs_expr, Type lhs, Expr *rhs_expr, Type rhs, const char *detail)
{
    if (lhs_expr && (lhs_expr->kind == EXPR_DEFAULT && !lhs_expr->typed_default) && rhs.kind != TY_UNKNOWN)
    {
        lhs_expr->type = rhs;
        return rhs;
    }
    if (rhs_expr && (rhs_expr->kind == EXPR_DEFAULT && !rhs_expr->typed_default) && lhs.kind != TY_UNKNOWN)
    {
        rhs_expr->type = lhs;
        return lhs;
    }
    if (lhs_expr && (lhs_expr->kind == EXPR_DEFAULT && !lhs_expr->typed_default) && rhs_expr && (rhs_expr->kind == EXPR_DEFAULT && !rhs_expr->typed_default))
    {
        sema_error(s, line, col, 1, "Default Literal", "Default literal requires a target type");
        return type_make(TY_UNKNOWN);
    }
    if (s->strict_null)
    {
        if (lhs.kind == TY_NULL && (rhs.kind == TY_STRING || rhs.kind == TY_CLASS))
        {
            rhs.nullable = 1;
            return rhs;
        }
        if (rhs.kind == TY_NULL && (lhs.kind == TY_STRING || lhs.kind == TY_CLASS))
        {
            lhs.nullable = 1;
            return lhs;
        }
        if (lhs.nullable || rhs.nullable)
            lhs.nullable = rhs.nullable = 1;
    }
    if (lhs.callable == 1 && rhs.callable > 1 && rhs_expr && type_assignable(s, lhs, rhs))
        return rhs_expr->type = lhs;
    if (rhs.callable == 1 && lhs.callable > 1 && lhs_expr && type_assignable(s, rhs, lhs))
        return lhs_expr->type = rhs;
    if (type_equal(lhs, rhs))
        return lhs;
    if (lhs.kind == TY_ANY || rhs.kind == TY_ANY)
        return type_make(TY_ANY);
    if (is_async_task_type(lhs) && is_async_task_type(rhs) && lhs.sub && rhs.sub)
    {
        sema_error(s, line, col, 1, "Type Mismatch", detail);
        return lhs;
    }
    if (type_assignable(s, lhs, rhs))
        return lhs;
    if (type_assignable(s, rhs, lhs))
        return rhs;
    {
        Type common = find_common_class_branch_type(s, lhs, rhs);
        if (common.kind != TY_UNKNOWN)
            return common;
    }
    if (is_numeric_kind(lhs.kind) && is_numeric_kind(rhs.kind))
    {
        if (is_float_kind(lhs.kind) || is_float_kind(rhs.kind))
        {
            if (is_float_kind(lhs.kind) && is_float_kind(rhs.kind))
            {
                int lb = float_bits(lhs.kind);
                int rb = float_bits(rhs.kind);
                return lb >= rb ? lhs : rhs;
            }
            else if (is_float_kind(lhs.kind))
                return lhs;
            else
                return rhs;
        }
        {
            int lb = int_bits(lhs.kind);
            int rb = int_bits(rhs.kind);
            int bits = lb > rb ? lb : rb;
            bool u = is_unsigned_kind(lhs.kind) || is_unsigned_kind(rhs.kind);
            TypeKind rk;
            if (bits <= 8) rk = u ? TY_U8 : TY_I8;
            else if (bits <= 16) rk = u ? TY_U16 : TY_I16;
            else if (bits <= 32) rk = u ? TY_U32 : TY_I32;
            else rk = u ? TY_U64 : TY_I64;
            return type_make(rk);
        }
    }
    if (lhs.kind == TY_NULL && (rhs.kind == TY_CLASS || rhs.kind == TY_PTR || rhs.kind == TY_STRING))
        return rhs;
    if (rhs.kind == TY_NULL && (lhs.kind == TY_CLASS || lhs.kind == TY_PTR || lhs.kind == TY_STRING))
        return lhs;
    sema_error(s, line, col, 1, "Type Mismatch",
               detail ? detail : "Branches must have compatible types");
    return lhs.kind != TY_UNKNOWN ? lhs : rhs;
}

static int types_support_switch_match(Type lhs, Type rhs)
{
    if ((lhs.kind == TY_NULL && (rhs.kind == TY_PTR || rhs.kind == TY_CLASS || rhs.kind == TY_STRING || rhs.kind == TY_NULL)) ||
        (rhs.kind == TY_NULL && (lhs.kind == TY_PTR || lhs.kind == TY_CLASS || lhs.kind == TY_STRING || lhs.kind == TY_NULL)))
        return 1;
    if (lhs.kind == TY_STRING && rhs.kind == TY_STRING)
        return 1;
    if (lhs.kind == TY_PTR && rhs.kind == TY_PTR && type_equal(lhs, rhs))
        return 1;
    if (lhs.kind == TY_CLASS && rhs.kind == TY_CLASS && type_equal(lhs, rhs))
        return 1;
    if (lhs.kind == TY_BOOL && rhs.kind == TY_BOOL)
        return 1;
    if (lhs.kind == TY_ENUM && rhs.kind == TY_ENUM && type_equal(lhs, rhs))
        return 1;
    if (is_numeric_kind(lhs.kind) && is_numeric_kind(rhs.kind))
        return 1;
    return 0;
}

static int prepare_call_args(Sema *s, int call_line, int call_col, ExprList *args, NameList *arg_names,
                             ParamList *typed_args, int is_variadic,
                             const Param *params, int param_count,
                             const char **param_names, const char *call_name,
                             int emit_errors, int materialize_defaults)
{
    if (!args || !arg_names || args->count != arg_names->count)
        return 1;
    if (typed_args && typed_args->count != args->count)
        return 1;

    int argc = args->count;
    int tail = is_variadic ? param_count - 1 : -1;
    if (is_variadic && (tail < 0 || !params || params[tail].type.kind != TY_ARRAY)) return 0;
    // Contextual typing may revisit a call after its arguments are already packed.
    if (is_variadic && argc == param_count && args->items[tail] &&
        args->items[tail]->kind == EXPR_ARRAY && args->items[tail]->v.array.variadic_pack) return 1;
    if (param_count <= 0)
    {
        if (call_has_named_args(arg_names) && emit_errors)
            sema_error(s, call_line, call_col, 1, "Invalid Named Argument",
                       "Named arguments are not supported for this callable");
        if (argc != 0 && emit_errors)
            sema_error_arg_count_named(s, call_line, call_col, 1, call_name ? call_name : "callable", 0);
        return argc == 0;
    }

    if (!param_names && call_has_named_args(arg_names))
    {
        if (emit_errors)
            sema_error(s, call_line, call_col, 1, "Invalid Named Argument",
                       "Named arguments are not supported for this callable");
        return 0;
    }

    int ok = 1;
    int missing_required = 0;
    int too_many = 0;
    int *mapping = (int *)kn_malloc(sizeof(int) * (size_t)(argc > 0 ? argc : 1));
    int *used = (int *)kn_malloc(sizeof(int) * (size_t)param_count);
    Expr **new_items = (Expr **)kn_malloc(sizeof(Expr *) * (size_t)param_count);
    const char **new_names = (const char **)kn_malloc(sizeof(const char *) * (size_t)param_count);
    Param *new_typed = typed_args ? (Param *)kn_malloc(sizeof(Param) * (size_t)param_count) : 0;
    if (!mapping || !used || !new_items || !new_names || (typed_args && !new_typed))
    {
        if (mapping) kn_free(mapping);
        if (used) kn_free(used);
        if (new_items) kn_free(new_items);
        if (new_names) kn_free(new_names);
        if (new_typed) kn_free(new_typed);
        return 1;
    }

    for (int i = 0; i < argc; i++) mapping[i] = -1;
    for (int i = 0; i < param_count; i++)
    {
        used[i] = 0;
        new_items[i] = 0;
        new_names[i] = 0;
        if (new_typed) kn_memset(&new_typed[i], 0, sizeof(Param));
    }

    // Keep the packed operand in one ABI slot. Its element expressions remain
    // in source order, including interleaved array expansions.
    Expr *packed = 0;
    if (is_variadic)
    {
        packed = new_expr(EXPR_ARRAY, call_line, call_col);
        packed->v.array.variadic_pack = 1;
        packed->type = params[tail].type;
        new_items[tail] = packed;
        if (new_typed) new_typed[tail].type = packed->type;
    }
    int next_pos = 0;
    int saw_named = 0;
    for (int i = 0; i < argc; i++)
    {
        const char *an = arg_names->items[i];
        Expr *arg = args->items[i];
        if (packed && (!an || !an[0]) && (next_pos >= tail || (arg && arg->is_expansion)))
        {
            next_pos = tail;
            mapping[i] = tail;
            if (arg && arg->is_expansion) packed->v.array.has_expansion = 1;
            exprlist_push(&packed->v.array.items, arg);
            continue;
        }
        if (arg && arg->is_expansion) ok = 0;
        if (an && an[0])
        {
            saw_named = 1;
            int idx = find_param_name_index(param_names, param_count, an);
            if (is_variadic && idx == tail)
            {
                if (emit_errors)
                    sema_error(s, call_line, call_col, 1, "Invalid Named Argument",
                               "Only fixed parameters can be named in a variadic call");
                ok = 0;
                continue;
            }
            if (idx < 0)
            {
                if (emit_errors)
                    sema_error_named_arg_unknown(s, args->items[i]->line, args->items[i]->col, 1, an);
                ok = 0;
                continue;
            }
            if (used[idx])
            {
                if (emit_errors)
                    sema_error_named_arg_duplicate(s, args->items[i]->line, args->items[i]->col, 1, an);
                ok = 0;
                continue;
            }
            mapping[i] = idx;
            used[idx] = 1;
            continue;
        }

        if (saw_named)
        {
            if (emit_errors)
                sema_error(s, args->items[i]->line, args->items[i]->col, 1,
                           "Invalid Named Argument", "Positional argument cannot follow named argument");
            ok = 0;
        }
        while (next_pos < param_count && used[next_pos]) next_pos++;
        if (next_pos >= param_count)
        {
            too_many = 1;
            ok = 0;
            continue;
        }
        mapping[i] = next_pos;
        used[next_pos] = 1;
        next_pos++;
    }

    for (int i = 0; i < argc; i++)
    {
        int idx = mapping[i];
        if (idx < 0 || idx >= param_count || idx == tail)
            continue;
        new_items[idx] = args->items[i];
        new_names[idx] = 0;
        if (new_typed)
        {
            new_typed[idx] = typed_args->items[i];
            new_typed[idx].materialized_default = 0;
        }
    }

    for (int i = 0; i < param_count; i++)
    {
        if (!new_items[i])
        {
            if (params && params[i].default_value)
            {
                new_items[i] = materialize_defaults ? clone_expr_subst(params[i].default_value, 0) : params[i].default_value;
                if (new_typed)
                {
                    new_typed[i].name = params[i].name;
                    new_typed[i].type = params[i].default_value->type;
                    new_typed[i].src = params[i].src;
                    new_typed[i].materialized_default = 1;
                }
                continue;
            }

            missing_required = 1;
            ok = 0;
            {
                Expr *dummy = new_expr(EXPR_DEFAULT, call_line, call_col);
                dummy->type = params ? params[i].type : type_make(TY_UNKNOWN);
                new_items[i] = dummy;
                if (new_typed)
                {
                    new_typed[i].name = params ? params[i].name : "";
                    new_typed[i].type = params ? params[i].type : type_make(TY_UNKNOWN);
                    new_typed[i].src = params ? params[i].src : s->src;
                    new_typed[i].materialized_default = 0;
                }
            }
            continue;
        }

        if ((new_items[i]->kind == EXPR_DEFAULT && !new_items[i]->typed_default))
        {
            if (params && params[i].default_value)
            {
                new_items[i] = materialize_defaults ? clone_expr_subst(params[i].default_value, 0) : params[i].default_value;
                if (new_typed)
                {
                    new_typed[i].type = params[i].default_value->type;
                    new_typed[i].src = params[i].src;
                    new_typed[i].materialized_default = 1;
                }
            }
            else
            {
                if (params)
                    new_items[i]->type = params[i].type;
                if (emit_errors)
                {
                    ok = 0;
                    char detail[256];
                    size_t off = 0;
                    detail[0] = 0;
                    kn_append(detail, sizeof(detail), &off, "Parameter '");
                    kn_append(detail, sizeof(detail), &off, params && params[i].name ? params[i].name : "?");
                    kn_append(detail, sizeof(detail), &off, "' does not have a default value");
                    sema_error(s, new_items[i]->line, new_items[i]->col, 1, "Default Argument", detail);
                }
                if (new_typed && params)
                {
                    new_typed[i].type = params[i].type;
                    new_typed[i].src = params[i].src;
                    new_typed[i].materialized_default = 0;
                }
            }
        }
    }

    // Keep formal slots for binding and ABI layout. Evaluate supplied values in
    // source order before evaluating any omitted defaults in declaration order.
    if (materialize_defaults && !args->evaluation_order && param_count > 1)
    {
        int step = 0;
        int *order = (int *)kn_malloc(sizeof(int) * (size_t)param_count);
        for (int i = 0; i < argc; i++)
        {
            int slot = mapping[i];
            if (slot < 0 || slot >= param_count || used[slot] == 2) continue;
            Expr *arg = args->items[i];
            if (arg && arg->kind == EXPR_DEFAULT && !arg->typed_default) continue;
            order[step++] = slot;
            used[slot] = 2;
        }
        for (int i = 0; i < param_count; i++)
            if (used[i] != 2) order[step++] = i;
        for (int i = 0; i < param_count; i++)
            if (order[i] != i) { args->evaluation_order = order; break; }
        if (!args->evaluation_order) kn_free(order);
    }

    if ((missing_required || too_many) && emit_errors)
        sema_error_arg_count_named(s, call_line, call_col, 1, call_name ? call_name : "callable", param_count);

    if (args->items) kn_free(args->items);
    if (arg_names->items) kn_free((void *)arg_names->items);
    args->items = new_items;
    args->count = param_count;
    args->cap = param_count;
    arg_names->items = new_names;
    arg_names->count = param_count;
    arg_names->cap = param_count;
    if (typed_args)
    {
        if (typed_args->items) kn_free(typed_args->items);
        typed_args->items = new_typed;
        typed_args->count = param_count;
        typed_args->cap = param_count;
    }
    else if (new_typed)
    {
        kn_free(new_typed);
    }

    kn_free(mapping);
    kn_free(used);
    return ok;
}

static int call_args_match_params(Sema *s, int call_line, int call_col, const ExprList *raw_args,
                                  const NameList *raw_names, const ParamList *raw_types,
                                  const ParamList *params, int is_variadic)
{
    if (!params)
        return 0;

    ExprList args = clone_exprlist_shallow(raw_args);
    NameList names = clone_namelist(raw_names);
    ParamList types = clone_paramlist_shallow(raw_types);
    const char **param_names = alloc_param_names_from_paramlist(params);
    int ok = prepare_call_args(s, call_line, call_col, &args, &names, &types, is_variadic,
                               params->items, params->count, param_names, 0, 0, 0);
    if (param_names) kn_free((void *)param_names);
    if (!ok)
    {
        if (args.items) kn_free(args.items);
        if (names.items) kn_free((void *)names.items);
        if (types.items) kn_free(types.items);
        return 0;
    }

    for (int i = 0; i < params->count; i++)
    {
        if (!call_arg_matches_param(s, args.items[i], types.items[i].type, params->items[i].type))
        {
            ok = 0;
            break;
        }
    }

    if (args.items) kn_free(args.items);
    if (names.items) kn_free((void *)names.items);
    if (types.items) kn_free(types.items);
    return ok;
}

static int call_args_shape_match_params(Sema *s, int call_line, int call_col, const ExprList *raw_args,
                                        const NameList *raw_names, const ParamList *raw_types,
                                        const ParamList *params, int is_variadic)
{
    if (!params)
        return 0;

    ExprList args = clone_exprlist_shallow(raw_args);
    NameList names = clone_namelist(raw_names);
    ParamList types = clone_paramlist_shallow(raw_types);
    const char **param_names = alloc_param_names_from_paramlist(params);
    int ok = prepare_call_args(s, call_line, call_col, &args, &names, &types, is_variadic,
                               params->items, params->count, param_names, 0, 0, 0);
    if (param_names) kn_free((void *)param_names);
    if (args.items) kn_free(args.items);
    if (names.items) kn_free((void *)names.items);
    if (types.items) kn_free(types.items);
    return ok;
}

static Type *infer_call_types(Sema *, Func *, const ExprList *, const ParamList *, const NameList *, int, int);
static Type *copy_and_validate_type_args(Sema *, const TypeList *, int, int);

// Check the substituted signature only. A rejected overload must not become
// an instance or have its body analyzed.
// Ranks are in source order. A better conversion at one position cannot
// compensate for a worse conversion at another position.
typedef struct CallCandidate
{
    void *declaration;
    ClassDecl *owner;
    int index;
    int generic;
    int variadic;
    int depth;
    unsigned char *ranks;
    struct CallCandidate *next;
} CallCandidate;

static int integer_conversion(Sema *s, Type dst, Expr *src)
{
    if (!is_integer_kind(dst.kind) || !is_integer_kind(src->type.kind)) return 0;
    int bits = int_bits(dst.kind);
    int source_bits = int_bits(src->type.kind);
    bool uns = is_unsigned_kind(dst.kind);
    if (bits < 1 || (uns == is_unsigned_kind(src->type.kind) && bits >= source_bits) ||
        (!uns && bits > source_bits)) return 0;
    int64_t value;
    if (!eval_const_expr(s, src, &value)) return 1;
    if (bits == 64)
    {
        // Full-width literals can use the high bit in the signed parser slot.
        if (!uns || value >= 0 || src->kind == EXPR_INT) return 0;
    }
    else
    {
        int64_t top = (int64_t)1 << (uns ? bits : bits - 1);
        if (value >= (uns ? 0 : -top) && value < top) return 0;
    }
    return 2;
}

static int conversion_rank(Sema *s, Type dst, Type src, Expr *expr, int generic)
{
    if (expr->kind == EXPR_DEFAULT && !expr->typed_default) return 0;
    if (type_equal(dst, src)) return generic ? 1 : 0;
    if (dst.kind == TY_ANY) return 4;
    if (src.kind == TY_ANY) return 5;
    if (!is_numeric_kind(dst.kind) || !is_numeric_kind(src.kind)) return 2;
    if (integer_conversion(s, dst, expr)) return -1;
    if (is_float_kind(dst.kind))
    {
        int width = float_bits(dst.kind);
        if (is_float_kind(src.kind) && float_bits(src.kind) > width) return -1;
        if (is_integer_kind(src.kind))
        {
            int precision = width == 16 ? 11 : width == 32 ? 24 : width == 64 ? 53 : 113;
            if (int_bits(src.kind) - !is_unsigned_kind(src.kind) > precision)
            {
                int64_t value;
                if (!eval_const_expr(s, expr, &value)) return -1;
                uint64_t magnitude = value < 0 ? 0 - (uint64_t)value : (uint64_t)value;
                while (magnitude && !(magnitude & 1)) magnitude >>= 1;
                if (precision < 64 && (magnitude >> precision)) return -1;
            }
        }
    }
    return 3;
}

static void add_call_candidate(Sema *s, CallCandidate **set, void *decl, ClassDecl *owner,
                               int index, int depth, const ExprList *exprs, const NameList *names,
                               const ParamList *actual, const ParamList *params, int variadic, int generic)
{
    int count = exprs ? exprs->count : 0;
    CallCandidate *entry = (CallCandidate *)kn_malloc(sizeof(CallCandidate) + (size_t)count);
    entry->declaration = decl;
    entry->owner = owner;
    entry->index = index;
    entry->depth = depth;
    entry->generic = generic;
    entry->variadic = variadic;
    entry->ranks = (unsigned char *)(entry + 1);
    int rest = 0;
    for (int i = 0; i < count; ++i)
    {
        int slot = i;
        if (names && i < names->count && names->items[i])
        {
            for (slot = 0; slot < params->count; ++slot)
                if (params->items[slot].name && !kn_strcmp(params->items[slot].name, names->items[i])) break;
        }
        int expand = exprs->items[i] && exprs->items[i]->is_expansion;
        if (variadic && (expand || slot >= params->count - 1)) rest = 1;
        if (rest) slot = params->count - 1;
        if (slot < 0 || slot >= params->count) { kn_free(entry); return; }
        Type target = params->items[slot].type;
        if (rest) target = type_immediate_elem(target);
        Type source = actual->items[i].type;
        if (expand)
        {
            if (rest && empty_expansion(exprs->items[i])) { entry->ranks[i] = 0; continue; }
            if (!rest || !expansion_matches(target, source)) { kn_free(entry); return; }
            source = type_immediate_elem(source);
        }
        int rank = conversion_rank(s, target, source, exprs->items[i], generic);
        // A sole, non-overloaded method still has its ordinary contextual
        // conversion checks (including the implicit property setter).
        if (rank < 0 && index >= 0 && !((Method *)decl)->is_overload &&
            !((Method *)decl)->is_constructor) rank = 6;
        if (rank < 0) { kn_free(entry); return; }
        entry->ranks[i] = (unsigned char)rank;
    }
    entry->next = *set;
    *set = entry;
}

static int call_dominates(CallCandidate *a, CallCandidate *b, int count)
{
    int better = 0;
    for (int i = 0; i < count; ++i)
    {
        if (a->ranks[i] > b->ranks[i]) return 0;
        if (a->ranks[i] < b->ranks[i]) better = 1;
    }
    if (better) return 1;
    if (a->variadic != b->variadic) return !a->variadic;
    if (a->generic != b->generic) return !a->generic;
    return a->depth < b->depth && a->owner && b->owner &&
           method_sig_equal((Method *)a->declaration, (Method *)b->declaration);
}

static void *select_call_candidate(CallCandidate *set, int count, ClassDecl **owner, int *index, int *ambiguous)
{
    CallCandidate *winner = 0;
    if (ambiguous) *ambiguous = 0;
    for (CallCandidate *a = set; a; a = a->next)
    {
        CallCandidate *b = set;
        while (b && (b == a || !call_dominates(b, a, count))) b = b->next;
        if (b) continue;
        if (winner)
        {
            if (ambiguous) *ambiguous = 1;
            winner = 0;
            break;
        }
        winner = a;
    }
    void *result = winner ? winner->declaration : 0;
    if (owner) *owner = winner ? winner->owner : 0;
    if (index) *index = winner ? winner->index : -1;
    while (set)
    {
        CallCandidate *next = set->next;
        kn_free(set);
        set = next;
    }
    return result;
}

static int matches_template_signature(Sema *s, Func *f, CallCandidate **set, const ExprList *exprs,
    const NameList *names, const ParamList *actual, const TypeList *explicit_args)
{
    int n=explicit_args ? explicit_args->count : 0;
    if (n && n!=f->type_param_count) return 0;
    Type *args=n ? copy_and_validate_type_args(s,explicit_args,f->line,f->col)
                 : infer_call_types(s,f,exprs,actual,names,-1,-1);
    if (!args) return 0;
    TypeSubst subst={0};
    subst.tmpl=f;
    subst.types=args;
    subst.count=f->type_param_count;
    int ok=1;
    for (int i=0; f->type_constraints && i<subst.count; ++i) {
        Type bound=f->type_constraints[i];
        if (bound.kind!=TY_UNKNOWN && (args[i].kind==TY_ANY || !type_assignable(s,bound,args[i])))
            ok=0;
    }
    if (ok) {
        ParamList params=clone_paramlist_shallow(&f->params);
        for (int i=0; i<params.count; ++i)
            params.items[i].type=subst_type(&subst,params.items[i].type);
        ok=call_args_match_params(s,0,0,exprs,names,actual,&params,f->is_variadic);
        if (ok) add_call_candidate(s, set, f, 0, -1, 0, exprs, names, actual, &params, f->is_variadic, 1);
        kn_free(params.items);
    }
    kn_free(args);
    return ok;
}

static Func *functable_find_call_match(FuncTable *t, Sema *s, const char *name,
                                          const ExprList *raw_args, const NameList *raw_names,
                                          const ParamList *arg_types, const TypeList *type_args, const char *unit,
                                          int require_no_unit, int *ambiguous_out)
{
    CallCandidate *set = 0;
    int explicit_count=type_args ? type_args->count : 0;
    if (ambiguous_out) *ambiguous_out = 0;
    if (!t || !name) return 0;
    const char *origin = raw_args ? raw_args->inferred_template : 0;
    for (int ordinary = 0; ordinary <= (origin != 0); ++ordinary)
    {
        const char *lookup = ordinary ? origin : name;
        for (int i = funcindex_first(&t->names, lookup); i >= 0; i = t->names.next[i])
        {
            Func *f = t->items[i];
            if (require_no_unit)
            {
                if (f->unit && f->unit[0])
                    continue;
            }
            else if (unit)
            {
                if (!f->unit || kn_strcmp(f->unit, unit) != 0)
                    continue;
            }
            if (func_is_generic_template(f))
            {
                if (!f->is_overload)
                {
                    if (call_args_shape_match_params(s, 0, 0, raw_args, raw_names, arg_types,
                                                     &f->params, f->is_variadic)) return f;
                }
                else if (!explicit_count || f->type_param_count == explicit_count)
                    matches_template_signature(s, f, &set, raw_args, raw_names, arg_types, type_args);
                continue;
            }
            if (explicit_count && f->is_overload) continue;
        if (!f->is_overload && !origin)
        {
            if (f->is_variadic) return f;
            for (int j = 0; raw_args && j < raw_args->count; ++j)
                if (raw_args->items[j] && raw_args->items[j]->is_expansion) return f;
            // A unique callback signature should diagnose the incompatible
            // parameter, even when type filtering would discard the call.
            for (int j = 0; j < f->params.count; ++j)
                if (f->params.items[j].type.callable &&
                    call_args_shape_match_params(s, 0, 0, raw_args, raw_names, arg_types,
                        &f->params, f->is_variadic)) return f;
        }
            if (!call_args_match_params(s, 0, 0, raw_args, raw_names, arg_types, &f->params, f->is_variadic))
                continue;
            if (!f->is_overload && !origin) return f;
            add_call_candidate(s, &set, f, 0, -1, 0, raw_args, raw_names, arg_types, &f->params, f->is_variadic, origin && !ordinary);
        }
    }
    return (Func *)select_call_candidate(set, raw_args ? raw_args->count : 0, 0, 0, ambiguous_out);
}

static Func *functable_find_call_by_name_in_unit(FuncTable *t, Sema *s, const char *name,
                                                    const ExprList *raw_args, const NameList *raw_names,
                                                    const ParamList *arg_types, const TypeList *type_args, const char *unit,
                                                    int *ambiguous_out)
{
    return functable_find_call_match(t, s, name, raw_args, raw_names, arg_types, type_args, unit, 0, ambiguous_out);
}

static Func *functable_find_call_by_name_without_unit(FuncTable *t, Sema *s, const char *name,
                                                         const ExprList *raw_args, const NameList *raw_names,
                                                         const ParamList *arg_types, const TypeList *type_args, int *ambiguous_out)
{
    return functable_find_call_match(t, s, name, raw_args, raw_names, arg_types, type_args, 0, 1, ambiguous_out);
}

static Func *functable_find_visible_qualified_call(FuncTable *t, Sema *s, const char *name,
                                                      const ExprList *raw_args, const NameList *raw_names,
                                                      const ParamList *arg_types, const TypeList *type_args, int *ambiguous_out)
{
    if (ambiguous_out) *ambiguous_out = 0;
    if (!t || !s || !name || !qname_has_dot(name)) return 0;

    int alias_authorized = 0;
    {
        const char *expanded = expand_alias_qualified_name(s, name);
        alias_authorized = expanded != name;
        name = expand_imported_symbol_qualified_name(s, expanded);
    }

    const char *member = qname_last_component(name);
    if (!member || member <= name + 1) return 0;
    size_t length = (size_t)(member - name - 1);
    char *unit = (char *)kn_malloc(length + 1);
    kn_memcpy(unit, name, length);
    unit[length] = 0;
    Func *match = 0;
    if (alias_authorized || module_accessible_by_namespace(s, unit) ||
        import_has_module_symbol(s, unit, member))
        match = functable_find_call_by_name_in_unit(t, s, member, raw_args, raw_names,
                                                   arg_types, type_args, unit, ambiguous_out);
    kn_free(unit);
    return match;
}

// Match concrete leaves in the parameter structure. No implicit common type
// is chosen for conflicting occurrences of the same type variable.
static int infer_generic_leaf(Func *f, Type formal, Type actual, Type *inferred, int *issue)
{
    if (formal.callable && actual.callable)
    {
        if (actual.callable == 3 || formal.package_count != actual.package_count ||
            !infer_generic_leaf(f, *formal.sub, *actual.sub, inferred, issue)) return 0;
        for (int i = 0; i < formal.package_count; ++i)
            if (!infer_generic_leaf(f, formal.package_elems[i], actual.package_elems[i], inferred, issue))
                return 0;
        return 1;
    }
    if (actual.kind == TY_UNKNOWN || actual.kind == TY_NULL) return 1;
    if (formal.kind == TY_CLASS)
    {
        int pos = type_param_index(f, formal.name);
        if (pos >= 0)
        {
            if (inferred[pos].kind != TY_UNKNOWN)
            {
                *issue = pos;
                return type_equal(inferred[pos], actual);
            }
            // A direct reference becomes a typed callback at the generic call boundary.
            // The original argument still carries its safety for the assignment check.
            if (actual.callable > 1) actual.callable = 1;
            inferred[pos] = actual;
            return 1;
        }
        if (is_async_task_type(formal) && formal.sub && is_async_task_type(actual) && actual.sub)
            return infer_generic_leaf(f, *formal.sub, *actual.sub, inferred, issue);
    }
    if (formal.kind == TY_ARRAY && actual.kind == TY_ARRAY)
        return infer_generic_leaf(f, type_immediate_elem(formal), type_immediate_elem(actual), inferred, issue);
    if (formal.kind == TY_PACKAGE && actual.kind == TY_PACKAGE && formal.package_count == actual.package_count)
        for (int i = 0; i < formal.package_count; ++i)
            if (!infer_generic_leaf(f, formal.package_elems[i], actual.package_elems[i], inferred, issue)) return 0;
    return 1;
}

static Type *infer_call_types(Sema *s, Func *f, const ExprList *exprs, const ParamList *args, const NameList *names, int line, int col)
{
    int issue = 0;
    Type *types = (Type *)kn_malloc(sizeof(Type) * (size_t)f->type_param_count);
    int rest = 0;
    for (int i = 0; i < f->type_param_count; ++i) types[i] = type_make(TY_UNKNOWN);
    for (int i = 0; i < args->count; ++i)
    {
        int j = i;
        if (names && i < names->count && names->items[i] && names->items[i][0])
        {
            for (j = 0; j < f->params.count; ++j)
                if (!kn_strcmp(names->items[i], f->params.items[j].name)) break;
        }
        int expand = exprs && exprs->items[i] && exprs->items[i]->is_expansion;
        if (f->is_variadic && (expand || j >= f->params.count - 1)) rest = 1;
        if (expand && empty_expansion(exprs->items[i])) continue;
        if (rest) j = f->params.count - 1;
        if (j < 0 || j >= f->params.count) continue;
        Type formal = f->params.items[j].type;
        if (rest && formal.kind == TY_ARRAY) formal = type_immediate_elem(formal);
        Type actual = args->items[i].type;
        if (expand && rest && actual.kind == TY_ARRAY) actual = type_immediate_elem(actual);
        if (!infer_generic_leaf(f, formal, actual, types, &issue)) goto fail;
    }
    for (int i = 0; i < f->type_param_count; ++i)
        if (types[i].kind == TY_UNKNOWN) { issue = i; goto fail; }
    return types;
fail:
    kn_free(types);
    if (line >= 0)
    {
        char detail[256];
        snprintf(detail, sizeof(detail), "Cannot infer consistent type argument for %s", f->type_params[issue]);
        sema_error(s, line, col, 1, "Generic Function", detail);
    }
    return 0;
}

static Func *instantiate_generic_func(Sema *s, Func *tmpl, Type *type_args, int type_arg_count, int line, int col)
{
    if (!s || !tmpl)
        return 0;
    if (!func_is_generic_template(tmpl))
        return tmpl;

    if (type_arg_count != tmpl->type_param_count)
    {
        sema_error(s, line, col, 1, "Generic Arity", "Wrong number of generic type arguments");
        return 0;
    }

    for (int i=0; tmpl->type_constraints && i<type_arg_count; ++i)
    {
        Type bound=tmpl->type_constraints[i];
        if (bound.kind!=TY_UNKNOWN && (type_args[i].kind==TY_ANY || !type_assignable(s,bound,type_args[i])))
        {
            sema_error(s,line,col,1,"Generic constraint",constraint_detail(type_args[i], bound));
            return 0;
        }
    }
    const char *key = generic_instance_key(tmpl, type_args, type_arg_count);
    GenericInst *existing = key ? genericinst_find(&s->generic_insts, key) : 0;
    if (existing && existing->func)
        return existing->func;
    if (!key || s->generic_insts.count >= 4096)
    {
        sema_error(s,line,col,1,"Generic Function","Instantiation limit exceeded");
        return 0;
    }

    TypeSubst subst;
    subst.tmpl = tmpl;
    subst.types = type_args;
    subst.count = type_arg_count;

    Func inst;
    kn_memset(&inst, 0, sizeof(inst));
    inst.name = generic_instance_name(tmpl, type_args, type_arg_count);
    inst.ret_type = subst_type(&subst, tmpl->ret_type);
    inst.params = clone_paramlist_subst(&tmpl->params, &subst);
    inst.type_params = 0;
    inst.type_param_count = 0;
    inst.type_param_cap = 0;
    inst.body = tmpl->body ? clone_stmt_subst(tmpl->body, &subst) : 0;
    inst.safety = tmpl->safety;
    inst.attrs = tmpl->attrs;
    inst.src = tmpl->src;
    inst.is_extern = tmpl->is_extern;
    inst.extern_abi = tmpl->extern_abi;
    inst.extern_symbol = tmpl->extern_symbol;
    inst.is_delegate = tmpl->is_delegate;
    inst.delegate_abi = tmpl->delegate_abi;
    inst.delegate_symbol_name = tmpl->delegate_symbol_name;
    inst.symbol_name = tmpl->symbol_name;
    inst.is_overload = tmpl->is_overload;
    inst.is_variadic = tmpl->is_variadic;
    inst.is_static = tmpl->is_static;
    inst.is_async = tmpl->is_async;
    inst.async_result_type = subst_type(&subst, tmpl->async_result_type);
    inst.is_generic_instance = 1;
    inst.generic_template_qname = tmpl->qname ? tmpl->qname : tmpl->name;
    inst.generic_arg_count = type_arg_count;
    if (type_arg_count > 0)
    {
        inst.generic_args = (Type *)kn_malloc(sizeof(Type) * (size_t)type_arg_count);
        for (int i = 0; i < type_arg_count; i++)
            inst.generic_args[i] = type_args[i];
    }
    inst.unit = tmpl->unit;
    inst.qname = generic_instance_qname(tmpl, type_args, type_arg_count);
    inst.line = tmpl->line;
    inst.col = tmpl->col;

    // Keep live declaration pointers stable throughout analysis. The flat AST is
    // extended after the last body has been checked.
    Func *out = (Func *)kn_malloc(sizeof(Func));
    if (!out) kn_die("out of memory");
    *out = inst;
    functable_add(&s->funcs, out);

    GenericInst gi;
    gi.key = key;
    gi.func = out;
    genericinst_add(&s->generic_insts, gi);
    return out;
}

static Type *copy_and_validate_type_args(Sema *s, const TypeList *src, int line, int col)
{
    if (!src || src->count <= 0)
        return 0;
    Type *out = (Type *)kn_malloc(sizeof(Type) * (size_t)src->count);
    if (!out) kn_die("out of memory");
    for (int i = 0; i < src->count; i++)
    {
        out[i] = src->items[i];
        validate_type_ref(s, &out[i], line, col, 0);
    }
    return out;
}

static bool name_has_dot(const char *name)
{
    if (!name) return false;
    for (const char *p = name; *p; p++)
        if (*p == '.') return true;
    return false;
}

static ClassDecl *find_class(Sema *s, const char *name)
{
    if (!s || !name || !s->classes || !s->classes->count) return 0;
    ClassDecl *best = 0;
    int best_score = 0;
    TypeNameQuery query = type_name_query(s, name);
    for (int slot = funcindex_first(&s->class_names, query.leaf); slot >= 0; slot = s->class_names.next[slot])
    {
        ClassDecl *c = &s->classes->items[slot / 2];
        int score = named_decl_match_score(s, &query,
                                           type_decl_lookup_name(c->name, c->qname, c->owner_type_qname),
                                           c->unit, c->qname);
        if (score > best_score)
        {
            best = c;
            best_score = score;
        }
    }
    return best;
}

static InterfaceDecl *find_interface(Sema *s, const char *name)
{
    if (!s || !name || !s->interfaces || !s->interfaces->count) return 0;
    InterfaceDecl *best = 0;
    int best_score = 0;
    TypeNameQuery query = type_name_query(s, name);
    for (int slot = funcindex_first(&s->interface_names, query.leaf); slot >= 0; slot = s->interface_names.next[slot])
    {
        InterfaceDecl *it = &s->interfaces->items[slot / 2];
        int score = named_decl_match_score(s, &query,
                                           type_decl_lookup_name(it->name, it->qname, it->owner_type_qname),
                                           it->unit, it->qname);
        if (score > best_score)
        {
            best = it;
            best_score = score;
        }
    }
    return best;
}

static StructDecl *find_struct(Sema *s, const char *name)
{
    if (!s || !name || !s->structs || !s->structs->count) return 0;
    StructDecl *best = 0;
    int best_score = 0;
    TypeNameQuery query = type_name_query(s, name);
    for (int slot = funcindex_first(&s->struct_names, query.leaf); slot >= 0; slot = s->struct_names.next[slot])
    {
        StructDecl *st = &s->structs->items[slot / 2];
        int score = named_decl_match_score(s, &query,
                                           type_decl_lookup_name(st->name, st->qname, st->owner_type_qname),
                                           st->unit, st->qname);
        if (score > best_score)
        {
            best = st;
            best_score = score;
        }
    }
    return best;
}

static EnumDecl *find_enum(Sema *s, const char *name)
{
    if (!s || !name || !s->enums || !s->enums->count) return 0;
    EnumDecl *best = 0;
    int best_score = 0;
    TypeNameQuery query = type_name_query(s, name);
    for (int slot = funcindex_first(&s->enum_names, query.leaf); slot >= 0; slot = s->enum_names.next[slot])
    {
        EnumDecl *en = &s->enums->items[slot / 2];
        int score = named_decl_match_score(s, &query,
                                           type_decl_lookup_name(en->name, en->qname, en->owner_type_qname),
                                           en->unit, en->qname);
        if (score > best_score)
        {
            best = en;
            best_score = score;
        }
    }
    return best;
}

static Field *find_field(ClassDecl *c, const char *name, int *out_index)
{
    if (!c || !name) return 0;
    for (int i = 0; i < c->fields.count; i++)
    {
        if (kn_strcmp(c->fields.items[i].name, name) == 0)
        {
            if (out_index) *out_index = i;
            return &c->fields.items[i];
        }
    }
    return 0;
}

static Field *find_struct_field(StructDecl *s, const char *name, int *out_index)
{
    if (!s || !name) return 0;
    for (int i = 0; i < s->fields.count; i++)
    {
        if (kn_strcmp(s->fields.items[i].name, name) == 0)
        {
            if (out_index) *out_index = i;
            return &s->fields.items[i];
        }
    }
    return 0;
}

static EnumItem *find_enum_item(EnumDecl *e, const char *name)
{
    if (!e || !name) return 0;
    for (int i = 0; i < e->items.count; i++)
        if (kn_strcmp(e->items.items[i].name, name) == 0)
            return &e->items.items[i];
    return 0;
}

static Method *find_method(ClassDecl *c, const char *name, const ParamList *params, int is_static, int *out_index)
{
    if (!c || !name) return 0;
    for (int i = 0; i < c->methods.count; i++)
    {
        Method *m = &c->methods.items[i];
        if (m->is_constructor) continue;
        if (kn_strcmp(m->name, name) != 0) continue;
        if (m->is_static != is_static) continue;
        if (!params_equal(&m->params, params)) continue;
        if (out_index) *out_index = i;
        return m;
    }
    return 0;
}

static Method *find_method_named_arity(ClassDecl *c, const char *name, int param_count, int is_static, int *out_index)
{
    if (!c || !name) return 0;
    for (int i = 0; i < c->methods.count; i++)
    {
        Method *m = &c->methods.items[i];
        if (m->is_constructor) continue;
        if (m->is_static != is_static) continue;
        if (m->params.count != param_count) continue;
        if (kn_strcmp(m->name, name) != 0) continue;
        if (out_index) *out_index = i;
        return m;
    }
    return 0;
}

static Method *find_static_method_by_name(ClassDecl *c, const char *name, int *out_index)
{
    if (!c || !name) return 0;
    for (int i = 0; i < c->methods.count; i++)
    {
        Method *m = &c->methods.items[i];
        if (m->is_constructor || !m->is_static) continue;
        if (kn_strcmp(m->name, name) != 0) continue;
        if (out_index) *out_index = i;
        return m;
    }
    return 0;
}

static const char *build_method_ref_qname(const ClassDecl *c, const char *method_name, int index)
{
    const char *cqn = c->qname ? c->qname : c->name;
    char idx_str[16];
    int n = 0, x = index;
    if (x == 0) idx_str[n++] = '0';
    else { while (x > 0 && n < 15) { idx_str[n++] = (char)('0' + (x % 10)); x /= 10; } }
    { int a = 0, b = n - 1; while (a < b) { char t = idx_str[a]; idx_str[a] = idx_str[b]; idx_str[b] = t; a++; b--; } }
    idx_str[n] = 0;
    size_t clen = kn_strlen(cqn);
    size_t mlen = kn_strlen(method_name);
    size_t ilen = (size_t)n;
    size_t total = clen + 1 + mlen + 1 + ilen + 1;
    char *out = (char *)kn_malloc(total);
    size_t off = 0;
    kn_memcpy(out + off, cqn, clen); off += clen;
    out[off++] = '$';
    kn_memcpy(out + off, method_name, mlen); off += mlen;
    out[off++] = '$';
    kn_memcpy(out + off, idx_str, ilen); off += ilen;
    out[off] = 0;
    return out;
}

static Method *find_ctor(Sema *s, ClassDecl *c, const ExprList *raw_args, const NameList *raw_names,
                        const ParamList *arg_types, int *out_index, int *ambiguous)
{
    if (!c) return 0;
    CallCandidate *set = 0;
    for (int i = 0; i < c->methods.count; i++)
    {
        Method *m = &c->methods.items[i];
        if (!m->is_constructor) continue;
        if (call_args_match_params(s, 0, 0, raw_args, raw_names, arg_types, &m->params, m->is_variadic))
            add_call_candidate(s, &set, m, c, i, 0, raw_args, raw_names, arg_types, &m->params, m->is_variadic, 0);
    }
    return (Method *)select_call_candidate(set, raw_args->count, 0, out_index, ambiguous);
}

static bool class_has_explicit_ctor(ClassDecl *c)
{
    if (!c) return false;
    for (int i = 0; i < c->methods.count; i++)
        if (c->methods.items[i].is_constructor)
            return true;
    return false;
}

static Field *find_field_hierarchy(Sema *s, ClassDecl *c, const char *name, ClassDecl **owner_out, int *index_out)
{
    ClassDecl *cur = c;
    while (cur)
    {
        int idx = -1;
        Field *f = find_field(cur, name, &idx);
        if (f)
        {
            if (owner_out) *owner_out = cur;
            if (index_out) *index_out = idx;
            return f;
        }
        if (!cur->base) break;
        cur = find_class(s, cur->base);
    }
    return 0;
}

static Method *find_method_hierarchy(Sema *s, ClassDecl *c, const char *name, const ParamList *params, int is_static, ClassDecl **owner_out, int *index_out)
{
    ClassDecl *cur = c;
    while (cur)
    {
        int idx = -1;
        Method *m = find_method(cur, name, params, is_static, &idx);
        if (m)
        {
            if (owner_out) *owner_out = cur;
            if (index_out) *index_out = idx;
            return m;
        }
        if (!cur->base) break;
        cur = find_class(s, cur->base);
    }
    return 0;
}

static Method *find_method_hierarchy_call(Sema *s, ClassDecl *c, const char *name, const ExprList *raw_args,
                                          const NameList *raw_names, const ParamList *arg_types, int is_static,
                                          ClassDecl **owner_out, int *index_out, int *ambiguous_out)
{
    if (ambiguous_out) *ambiguous_out = 0;
    ClassDecl *cur = c;
    CallCandidate *set = 0;
    int depth = 0;
    while (cur)
    {
        for (int i = 0; i < cur->methods.count; i++)
        {
            Method *m = &cur->methods.items[i];
            if (m->is_constructor) continue;
            if (m->is_static != is_static) continue;
            int ordinary = kn_strcmp(m->name, name) != 0;
            if (ordinary && (!raw_args->inferred_template ||
                kn_strcmp(m->name, raw_args->inferred_template))) continue;
            if (!call_args_match_params(s, 0, 0, raw_args, raw_names, arg_types, &m->params, m->is_variadic))
                continue;
            add_call_candidate(s, &set, m, cur, i, depth, raw_args, raw_names, arg_types, &m->params, m->is_variadic, raw_args->inferred_template && !ordinary);
        }
        if (!cur->base) break;
        cur = find_class(s, cur->base);
        depth++;
    }
    return (Method *)select_call_candidate(set, raw_args->count, owner_out, index_out, ambiguous_out);
}

static Method *find_method_named_arity_hierarchy(Sema *s, ClassDecl *c, const char *name,
                                                 int param_count, int is_static,
                                                 ClassDecl **owner_out, int *index_out)
{
    ClassDecl *cur = c;
    while (cur)
    {
        int idx = -1;
        Method *m = find_method_named_arity(cur, name, param_count, is_static, &idx);
        if (m)
        {
            if (owner_out) *owner_out = cur;
            if (index_out) *index_out = idx;
            return m;
        }
        if (!cur->base) break;
        cur = find_class(s, cur->base);
    }
    return 0;
}

static const char *property_accessor_name(const char *prefix, const char *name)
{
    if (!prefix || !name) return name;
    size_t plen = kn_strlen(prefix);
    size_t nlen = kn_strlen(name);
    char *out = (char *)kn_malloc(plen + nlen + 1);
    if (!out) kn_die("out of memory");
    kn_memcpy(out, prefix, plen);
    kn_memcpy(out + plen, name, nlen);
    out[plen + nlen] = 0;
    return out;
}

static const char *property_getter_name(const char *name)
{
    return property_accessor_name("__propget$", name);
}

static const char *property_setter_name(const char *name)
{
    return property_accessor_name("__propset$", name);
}

static Method *find_property_getter_hierarchy(Sema *s, ClassDecl *c, const char *name,
                                              int is_static, ClassDecl **owner_out, int *index_out)
{
    return find_method_named_arity_hierarchy(s, c, property_getter_name(name), 0,
                                             is_static, owner_out, index_out);
}

static Method *find_property_setter_hierarchy(Sema *s, ClassDecl *c, const char *name,
                                              int is_static, ClassDecl **owner_out, int *index_out)
{
    return find_method_named_arity_hierarchy(s, c, property_setter_name(name), 1,
                                             is_static, owner_out, index_out);
}

static Method *find_instance_accessor(Sema *s, const char *type, const char *property, bool setter,
                                      ClassDecl **owner, int *index)
{
    ClassDecl *c = find_class(s, type);
    InterfaceDecl *iface = c ? NULL : find_interface(s, type);
    if (!c && !iface) return NULL;
    const char *name = setter ? property_setter_name(property) : property_getter_name(property);
    if (c) return find_method_named_arity_hierarchy(s, c, name, setter ? 1 : 0, 0, owner, index);
    for (int i = 0; i < iface->methods.count; i++)
    {
        Method *m = &iface->methods.items[i];
        if (!m->is_static && kn_strcmp(m->name, name) == 0)
        {
            if (index) *index = i;
            return m;
        }
    }
    return NULL;
}

static ClassDecl *class_from_type(Sema *s, Type t)
{
    if (t.kind != TY_CLASS) return 0;
    return find_class(s, t.name);
}

static bool class_is_derived_from(Sema *s, ClassDecl *c, ClassDecl *base)
{
    if (!c || !base) return false;
    ClassDecl *cur = c;
    int guard = 0;
    while (cur && guard++ < 256)
    {
        if (cur == base) return true;
        if (!cur->base) break;
        cur = find_class(s, cur->base);
    }
    return false;
}

static bool class_implements_interface(Sema *s, ClassDecl *c, const char *iface)
{
    if (!c || !iface) return false;
    for (int i = 0; i < c->interface_count; i++)
        if (kn_strcmp(c->interfaces[i], iface) == 0) return true;
    if (c->base)
    {
        ClassDecl *b = find_class(s, c->base);
        if (b && class_implements_interface(s, b, iface))
            return true;
    }
    return false;
}

static const char *invalid_cast_detail(Type src, Type dst)
{
    const char *st = type_name(src);
    const char *dt = type_name(dst);
    char buf[192];
    size_t off = 0;
    kn_append(buf, sizeof(buf), &off, "Cannot cast ");
    kn_append(buf, sizeof(buf), &off, st);
    kn_append(buf, sizeof(buf), &off, " to ");
    kn_append(buf, sizeof(buf), &off, dt);
    char *out = (char *)kn_malloc(off + 1);
    if (!out) return "Invalid cast";
    kn_memcpy(out, buf, off + 1);
    return out;
}

static bool explicit_object_cast_allowed(Sema *s, Type dst, Type src)
{
    if (!s || dst.kind != TY_CLASS)
        return false;
    if (src.kind == TY_NULL)
        return true;
    if (src.kind != TY_CLASS || !dst.name || !src.name)
        return false;
    if (type_equal(dst, src))
        return true;

    ClassDecl *dst_c = find_class(s, dst.name);
    ClassDecl *src_c = find_class(s, src.name);
    InterfaceDecl *dst_i = find_interface(s, dst.name);
    InterfaceDecl *src_i = find_interface(s, src.name);

    if (dst_c && src_c)
        return class_is_derived_from(s, src_c, dst_c) || class_is_derived_from(s, dst_c, src_c);

    if (dst_i && src_i)
        return true;

    if (dst_i && src_c)
    {
        if (class_implements_interface(s, src_c, dst.name))
            return true;
        return !src_c->is_sealed;
    }

    if (dst_c && src_i)
    {
        if (class_implements_interface(s, dst_c, src.name))
            return true;
        return !dst_c->is_sealed;
    }

    return false;
}

static bool any_is_supported_target(Type t)
{
    if (t.kind == TY_ANY || t.kind == TY_BOOL || t.kind == TY_CHAR ||
        is_float_kind(t.kind) || t.kind == TY_STRING || is_integer_kind(t.kind) ||
        t.kind == TY_CLASS)
        return true;
    if (t.kind == TY_ENUM)
        return true;
    return false;
}

static bool is_function_object_type(Sema *s, Type t)
{
    if (t.kind != TY_CLASS || !t.name) return false;
    if (kn_strcmp(t.name, "IO.Type.Object.Function") == 0)
        return true;
    ClassDecl *c = find_class(s, t.name);
    ClassDecl *base = find_class(s, "IO.Type.Object.Function");
    if (!c || !base) return false;
    return class_is_derived_from(s, c, base);
}

static bool is_block_object_type(Type t)
{
    return t.kind == TY_CLASS && t.name && kn_strcmp(t.name, "IO.Type.Object.Block") == 0;
}

static int package_field_alias_index(const NameList *fields, const char *name)
{
    if (!fields || !name) return -1;
    for (int i = 0; i < fields->count; i++)
        if (fields->items[i] && kn_strcmp(fields->items[i], name) == 0)
            return i;
    return -1;
}

static void validate_package_field_aliases(Sema *s, const NameList *fields, Type package_type, int line, int col)
{
    if (!fields || fields->count <= 0)
        return;
    if (package_type.kind != TY_PACKAGE)
    {
        sema_error(s, line, col, 1, "Invalid Package Fields", "Package field names require a Package value");
        return;
    }
    if (fields->count != package_type.package_count)
        sema_error(s, line, col, 1, "Package Field Count", "Package field count mismatch");
    for (int i = 0; i < fields->count; i++)
    {
        for (int j = i + 1; j < fields->count; j++)
        {
            if (fields->items[i] && fields->items[j] && kn_strcmp(fields->items[i], fields->items[j]) == 0)
                sema_error(s, line, col, 1, "Duplicate Package Field", "Package field names cannot repeat");
        }
    }
}

static Expr *make_int_literal_expr(int line, int col, int64_t value)
{
    Expr *idx = new_expr(EXPR_INT, line, col);
    idx->v.int_val = value;
    idx->type = type_make(TY_INT);
    return idx;
}

static int block_record_ip(BlockRecordList *records, const char *name)
{
    if (!records || !name) return -1;
    for (int i = 0; i < records->count; i++)
    {
        if (kn_strcmp(records->items[i].name, name) == 0)
            return records->items[i].ip;
    }
    return -1;
}

static bool collect_qualified_parts(Expr *e, const char **parts, int *count, int max)
{
    if (!e || !parts || !count) return false;
    if (e->kind == EXPR_VAR)
    {
        if (*count < max) parts[(*count)++] = e->v.var.name;
        return true;
    }
    if (e->kind == EXPR_MEMBER)
    {
        if (!collect_qualified_parts(e->v.member.recv, parts, count, max))
            return false;
        if (*count < max) parts[(*count)++] = e->v.member.name;
        return true;
    }
    return false;
}

static const char *build_qualified_call_name(Sema *s, Expr *recv, const char *member)
{
    const char *parts[32];
    int count = 0;
    if (!collect_qualified_parts(recv, parts, &count, (int)(sizeof(parts) / sizeof(parts[0]))))
        return 0;
    if (count <= 0) return 0;
    if (scope_find(s->scope, parts[0]))
        return 0;
    size_t total = 0;
    for (int i = 0; i < count; i++)
        total += kn_strlen(parts[i]) + (i > 0 ? 1 : 0);
    if (member)
        total += kn_strlen(member) + 1;
    char *out = (char *)kn_malloc(total + 1);
    if (!out) return 0;
    size_t off = 0;
    for (int i = 0; i < count; i++)
    {
        if (i > 0) out[off++] = '.';
        size_t len = kn_strlen(parts[i]);
        kn_memcpy(out + off, parts[i], len);
        off += len;
    }
    if (member)
    {
        if (off > 0) out[off++] = '.';
        size_t len = kn_strlen(member);
        kn_memcpy(out + off, member, len);
        off += len;
    }
    out[off] = 0;
    return out;
}

static Expr *build_qualified_symbol_expr(const char *qname, int line, int col)
{
    Expr *expr = 0;
    const char *part = qname;
    if (!qname || !qname[0]) return 0;

    while (*part)
    {
        const char *end = part;
        size_t len;
        char *name;
        while (*end && *end != '.')
            end++;
        len = (size_t)(end - part);
        name = (char *)kn_malloc(len + 1);
        if (!name) kn_die("out of memory");
        kn_memcpy(name, part, len);
        name[len] = 0;

        if (!expr)
        {
            expr = new_expr(EXPR_VAR, line, col);
            expr->v.var.name = name;
        }
        else
        {
            Expr *mem = new_expr(EXPR_MEMBER, line, col);
            mem->v.member.recv = expr;
            mem->v.member.name = name;
            mem->v.member.is_static = 0;
            mem->v.member.static_type = 0;
            mem->v.member.field_index = -1;
            mem->v.member.field_owner = 0;
            mem->v.member.is_enum_const = 0;
            mem->v.member.enum_value = 0;
            mem->v.member.enum_type = 0;
            expr = mem;
        }

        if (!*end)
            break;
        part = end + 1;
    }

    return expr;
}

static const char *split_qualified_owner_member(const char *qname, const char **member_out)
{
    const char *last = 0;
    size_t len;
    char *owner;
    if (member_out) *member_out = 0;
    if (!qname) return 0;
    for (const char *p = qname; *p; p++)
        if (*p == '.') last = p;
    if (!last || last == qname || !last[1])
        return 0;
    len = (size_t)(last - qname);
    owner = (char *)kn_malloc(len + 1);
    if (!owner) kn_die("out of memory");
    kn_memcpy(owner, qname, len);
    owner[len] = 0;
    if (member_out) *member_out = last + 1;
    return owner;
}

static EnumDecl *resolve_enum_qual_expr(Sema *s, Expr *e)
{
    if (!s || !e) return 0;

    if (e->kind == EXPR_VAR)
        return find_visible_enum(s, e->v.var.name);

    {
        const char *qname = build_qualified_call_name(s, e, 0);
        if (qname)
            return find_visible_enum(s, qname);
    }
    return 0;
}

static bool type_assignable(Sema *s, Type dst, Type src)
{
    if (dst.nullable && src.kind == TY_NULL) return true;
    dst.nullable = src.nullable = 0;
    if (dst.callable == 1) return type_equal(dst, src);
    if (src.callable && dst.name && dst.kind == TY_CLASS &&
        kn_strcmp(dst.name, "IO.Type.Object.Function") == 0) return true;
    if (type_equal(dst, src)) return true;
    if (is_async_task_type(dst))
        return !dst.sub && is_async_task_type(src);
    if (dst.kind == TY_ARRAY && src.kind == TY_ARRAY)
    {
        Type dst_elem = type_immediate_elem(dst);
        Type src_elem = type_immediate_elem(src);
        return type_equal(dst_elem, src_elem) &&
            (dst.array_len < 0 || dst.array_len == src.array_len);
    }
    if (dst.kind == TY_PACKAGE && src.kind == TY_PACKAGE)
    {
        if (dst.package_count != src.package_count)
            return false;
        for (int i = 0; i < dst.package_count; i++)
            if (!type_assignable(s, dst.package_elems[i], src.package_elems[i]))
                return false;
        return true;
    }
    if (src.kind == TY_NULL)
    {
        if (dst.kind == TY_ANY || dst.kind == TY_PTR || dst.kind == TY_CLASS || dst.kind == TY_STRING)
            return true;
        return false;
    }
    if (dst.kind == TY_ANY && src.kind != TY_VOID)
        return true;
    if (src.kind == TY_ANY)
        return is_integer_kind(dst.kind) || is_float_kind(dst.kind) || dst.kind == TY_BOOL || dst.kind == TY_STRING;
    if (dst.kind == TY_PTR && src.kind == TY_ARRAY)
    {
        Type dst_elem = type_immediate_elem(dst);
        Type src_elem = type_immediate_elem(src);
        return dst_elem.kind == TY_VOID || type_equal(dst_elem, src_elem);
    }
    if (dst.kind == TY_PTR && dst.elem == TY_CHAR && src.kind == TY_STRING)
        return true;
    if (dst.kind == TY_STRING && src.kind == TY_CHAR)
        return true;
    if (is_integer_kind(dst.kind) && is_integer_kind(src.kind))
        return true;
    if (dst.kind == TY_PTR && is_integer_kind(src.kind))
        return true;
    if (is_float_kind(dst.kind) && is_numeric_kind(src.kind))
        return true;
    if (dst.kind == TY_CLASS && src.kind == TY_CLASS)
    {
        ClassDecl *dst_c = find_class(s, dst.name);
        ClassDecl *src_c = find_class(s, src.name);
        InterfaceDecl *dst_i = find_interface(s, dst.name);
        if (dst_c && src_c && class_is_derived_from(s, src_c, dst_c))
            return true;
        if (dst_i && src_c && class_implements_interface(s, src_c, dst.name))
            return true;
    }
    return false;
}

static void check_implicit_conversion(Sema *s, Type dst, Expr *src)
{
    if (s && s->strict_null && src && !dst.nullable && (dst.kind == TY_STRING || dst.kind == TY_CLASS))
        src->requires_non_null = 1;
    if (src && dst.callable == 1 && src->type.callable == 2 && type_assignable(s, dst, src->type))
        src->type = dst;
    if (!s || !src) return;
    if (src->type.kind == TY_ANY && dst.kind != TY_ANY && type_assignable(s, dst, src->type))
        src->implicit_unbox = dst.kind;
    int conversion = integer_conversion(s, dst, src);
    if (!conversion) return;
    if (conversion == 1)
    {
        sema_error(s, src->line, src->col, 1, "Lossy Conversion",
                   sema_detail("Use explicit cast from ", type_name(src->type), " to ", type_name(dst)));
        return;
    }
    sema_error(s, src->line, src->col, 1,
            dst.kind == TY_BYTE ? "Byte Overflow" : "Integer Overflow",
            dst.kind == TY_BYTE ? "byte range is 0..255" : sema_detail("Constant does not fit ", type_name(dst), "", ""));
}

static void check_access(Sema *s, ClassDecl *owner, Access access, int line, int col)
{
    if (!owner) return;
    switch (access)
    {
    case ACC_PUBLIC:
        return;
    case ACC_PRIVATE:
        if (!s->current_class || s->current_class != owner)
            sema_error(s, line, col, 1, "Access Violation", "Private member not accessible");
        return;
    case ACC_PROTECTED:
        if (!s->current_class || !(s->current_class == owner || class_is_derived_from(s, s->current_class, owner)))
            sema_error(s, line, col, 1, "Access Violation", "Protected member not accessible");
        return;
    case ACC_INTERNAL:
        // Treat Internal as Public for now (single-module compilation).
        return;
    default:
        return;
    }
}

static const char *builtin_std_module_alias(const char *alias);

static const KnStdFunc *resolve_std_by_local(Sema *s, const char *local)
{
    if (s && s->imports && local)
    {
        for (int i = 0; i < s->imports->count; i++)
        {
            ImportMap *m = &s->imports->items[i];
            if (!import_in_current_unit(s, m))
                continue;
            if (m->kind != IMPORT_LOCAL_ALIAS || !m->local || !m->remote) continue;
            if (kn_strcmp(m->local, local) == 0)
                return resolve_std_by_qualified_name(s, m->remote);
        }
    }
    if (local && qname_has_dot(local))
        return resolve_std_by_qualified_name(s, local);
    const char *expanded = expand_local_symbol_alias(s, local);
    if (expanded && expanded != local && qname_has_dot(expanded))
        return resolve_std_by_qualified_name(s, expanded);
    for (int i = 0; i < s->imports->count; i++)
    {
        ImportMap *m = &s->imports->items[i];
        if (!import_in_current_unit(s, m))
            continue;
        if (m->kind == IMPORT_SYMBOL && m->global && kn_strcmp(m->local, local) == 0)
            return kn_std_find(m->module, m->remote);
    }
    return 0;
}

static const char *find_scoped_symbol_module(Sema *s, const char *local)
{
    if (!s || !local) return 0;
    for (int i = 0; i < s->imports->count; i++)
    {
        ImportMap *m = &s->imports->items[i];
        if (!import_in_current_unit(s, m))
            continue;
        if (m->kind != IMPORT_SYMBOL) continue;
        if (m->global) continue;
        if (kn_strcmp(m->local, local) != 0) continue;
        return m->module;
    }
    return 0;
}

static const char *resolve_std_symbol_in_module(Sema *s, const char *module, const char *local)
{
    if (!module || !local) return local;
    for (int i = 0; i < s->imports->count; i++)
    {
        ImportMap *m = &s->imports->items[i];
        if (!import_in_current_unit(s, m))
            continue;
        if (m->kind != IMPORT_SYMBOL) continue;
        if (m->global) continue;
        if (kn_strcmp(m->module, module) != 0) continue;
        if (kn_strcmp(m->local, local) != 0) continue;
        return m->remote;
    }
    return local;
}

static bool std_module_is_always_available(const char *module)
{
    if (!module) return false;
    // Base IO.Type conversions/types are treated as language-level facilities.
    return kn_strcmp(module, "IO.Type") == 0 ||
           kn_strcmp(module, "IO.Collection.dict") == 0 ||
           kn_strcmp(module, "IO.Collection.list") == 0 ||
           kn_strcmp(module, "IO.Collection.set") == 0;
}

static bool sema_knows_standard_module(Sema *s, const char *module)
{
    if (!module)
        return false;
    if (kn_std_module_has(module))
        return true;
    for (int i = 0; s && i < s->known_standard_module_count; i++)
        if (s->known_standard_modules[i] &&
            kn_strcmp(s->known_standard_modules[i], module) == 0)
            return true;
    return false;
}

static bool std_module_accessible(Sema *s, const char *module, const char *name)
{
    if (!s || !module || !name) return false;
    if (std_module_is_always_available(module))
        return true;
    if (import_has_alias_for_module(s, module))
        return false;
    for (int i = 0; i < s->imports->count; i++)
    {
        ImportMap *m = &s->imports->items[i];
        if (!import_in_current_unit(s, m))
            continue;
        if (!m->module || kn_strcmp(m->module, module) != 0)
            continue;
        if (m->kind == IMPORT_OPEN)
            return true;
        if (m->kind == IMPORT_SYMBOL && !m->global && m->local && kn_strcmp(m->local, name) == 0)
            return true;
    }
    return false;
}

static const KnStdFunc *resolve_std_by_module_member(Sema *s, const char *module, const char *name)
{
    if (!module || !name) return 0;
    if (!std_module_accessible(s, module, name))
        return 0;
    const char *resolved = resolve_std_symbol_in_module(s, module, name);
    return kn_std_find(module, resolved);
}

static const KnStdFunc *resolve_std_by_alias(Sema *s, const char *alias, const char *name)
{
    const char *builtin_module = builtin_std_module_alias(alias);
    if (builtin_module)
        return kn_std_find(builtin_module, name);
    for (int i = 0; i < s->imports->count; i++)
    {
        ImportMap *m = &s->imports->items[i];
        if (!import_in_current_unit(s, m))
            continue;
        if (m->kind == IMPORT_ALIAS && kn_strcmp(m->local, alias) == 0)
        {
            const char *resolved = resolve_std_symbol_in_module(s, m->module, name);
            return kn_std_find(m->module, resolved);
        }
    }
    return 0;
}

static const KnStdFunc *resolve_std_by_qualified_name(Sema *s, const char *qname)
{
    if (!s || !qname) return 0;
    const char *last = 0;
    for (const char *p = qname; *p; p++)
        if (*p == '.') last = p;
    if (!last || last == qname) return 0;

    size_t mlen = (size_t)(last - qname);
    char *module = (char *)kn_malloc(mlen + 1);
    if (!module) return 0;
    kn_memcpy(module, qname, mlen);
    module[mlen] = 0;
    const char *name = last + 1;

    const KnStdFunc *std = 0;
    if (kn_std_module_has(module))
        std = resolve_std_by_module_member(s, module, name);
    if (!std)
        std = resolve_std_by_alias(s, module, name);

    kn_free(module);
    return std;
}

static bool top_level_access_allows_alias(Access access)
{
    return access == ACC_PUBLIC || access == ACC_INTERNAL;
}

static bool alias_target_is_visible(Sema *s, const char *target)
{
    const char *member = 0;
    const char *owner_name = 0;
    bool visible = false;
    if (!s || !target || !target[0]) return false;

    target = expand_local_symbol_alias(s, target);

    if (resolve_std_by_qualified_name(s, target))
        return true;
    if (!name_has_dot(target) && resolve_std_by_local(s, target))
        return true;

    if (name_has_dot(target))
    {
        if (functable_find_visible_qualified(&s->funcs, s, target))
            return true;
    }
    else
    {
        if (s->current_unit && s->current_unit[0])
        {
            if (functable_find_by_name_in_unit(&s->funcs, target, s->current_unit))
                return true;
        }
        else if (functable_find_by_name_without_unit(&s->funcs, target))
            return true;
    }

    if (find_visible_class(s, target) || find_visible_interface(s, target) ||
        find_visible_struct(s, target) || find_visible_enum(s, target))
        return true;

    owner_name = split_qualified_owner_member(target, &member);
    if (!owner_name || !member || !member[0])
        return false;

    {
        EnumDecl *en = find_visible_enum(s, owner_name);
        if (en && find_enum_item(en, member))
            visible = true;
    }

    if (!visible)
    {
        ClassDecl *c = find_visible_class(s, owner_name);
        if (c)
        {
            ClassDecl *field_owner = 0;
            int field_index = -1;
            int method_index = -1;
            Field *f = find_field_hierarchy(s, c, member, &field_owner, &field_index);
            Method *sm = find_static_method_by_name(c, member, &method_index);
            ClassDecl *prop_owner = 0;
            int prop_index = -1;
            Method *getter = find_property_getter_hierarchy(s, c, member, 1, &prop_owner, &prop_index);
            if (f && f->is_static && top_level_access_allows_alias(f->access))
                visible = true;
            if (sm && top_level_access_allows_alias(sm->access))
                visible = true;
            if (getter && top_level_access_allows_alias(getter->access))
                visible = true;
        }
    }

    kn_free((void *)owner_name);
    return visible;
}

static const char *func_runtime_symbol_name(const Func *f)
{
    if (!f)
        return 0;
    if (f->is_delegate)
    {
        if (f->delegate_symbol_name && f->delegate_symbol_name[0])
            return f->delegate_symbol_name;
        return f->name;
    }
    if (f->is_extern)
    {
        if (f->extern_symbol && f->extern_symbol[0])
            return f->extern_symbol;
        return f->name;
    }
    return 0;
}

static const char *resolve_builtin_symbol_arg_name(Sema *s, Expr *arg)
{
    if (!s || !arg || arg->kind != EXPR_FUNC_REF || !arg->v.func_ref.qname ||
        arg->v.func_ref.builtin_id != KN_BUILTIN_NONE)
        return 0;
    {
        Func *fs = functable_find(&s->funcs, arg->v.func_ref.qname);
        if (!fs)
            return 0;
        return func_runtime_symbol_name(fs);
    }
}

static const char *resolve_builtin_owner_arg_name(Sema *s, Expr *arg)
{
    if (!s || !arg || arg->kind != EXPR_FUNC_REF || !arg->v.func_ref.qname ||
        arg->v.func_ref.builtin_id != KN_BUILTIN_NONE)
        return 0;
    {
        Func *fs = functable_find(&s->funcs, arg->v.func_ref.qname);
        if (!fs)
            return 0;
        return fs->qname ? fs->qname : fs->name;
    }
}

static Type sema_builtin_arg_with_expected(Sema *s, Expr *arg, Type expected, const char *detail,
                                           KnBuiltinKind kind, int arg_index)
{
    Type at = sema_expr_with_expected(s, arg, expected, detail);
    if (kind == KN_BUILTIN_IO_SYSTEM_GET_SYMBOL && arg_index == 1)
    {
        const char *symbol = resolve_builtin_symbol_arg_name(s, arg);
        if (symbol && symbol[0])
        {
            arg->kind = EXPR_STRING;
            arg->v.str_val.ptr = symbol;
            arg->v.str_val.len = (int)kn_strlen(symbol);
            arg->type = type_make(TY_STRING);
            at = arg->type;
        }
    }
    if ((kind == KN_BUILTIN_IO_META_OF ||
         kind == KN_BUILTIN_IO_META_HAS ||
         kind == KN_BUILTIN_IO_META_FIND) && arg_index == 0)
    {
        const char *owner = resolve_builtin_owner_arg_name(s, arg);
        if (owner && owner[0])
        {
            arg->kind = EXPR_STRING;
            arg->v.str_val.ptr = owner;
            arg->v.str_val.len = (int)kn_strlen(owner);
            arg->type = type_make(TY_STRING);
            at = arg->type;
        }
    }
    return at;
}

static Type lower_invoke_builtin_ref(Sema *s, Expr *invoke, KnBuiltinKind kind, ParamList *args)
{
    const KnStdFunc *std = kn_std_find_by_kind(kind);
    if (!std)
        sema_error(s, invoke->line, invoke->col, 1, "Unknown Function", "Builtin function reference not found");

    Type conv_dst = type_make(TY_UNKNOWN);
    int is_conv = builtin_conv_target(std->kind, &conv_dst);
    int is_vararg = builtin_is_vararg(std->kind);
    if (!is_vararg && invoke->v.invoke.args.count != std->param_count)
        sema_error_arg_count_named(s, invoke->line, invoke->col, 1, std->name, std->param_count);

    for (int i = 0; i < invoke->v.invoke.args.count; i++)
    {
        Expr *arg = invoke->v.invoke.args.items[i];
        Type pt = is_vararg ? std->params[0] : std->params[i];
        Type at = sema_builtin_arg_with_expected(s, arg, pt, "Default literal requires parameter type", kind, i);
        if (args && i < args->count)
        {
            args->items[i].type = at;
            args->items[i].name = "";
            args->items[i].src = s->src;
            args->items[i].materialized_default = 0;
        }
        if (is_conv && at.kind == TY_PTR && is_integer_kind(conv_dst.kind))
            check_ptr_safety(s, arg->line, arg->col, 1, "Safe function cannot cast pointer to integer");
        check_int_to_ptr_safety(s, pt, at, arg);
        if (!type_assignable(s, pt, at))
            sema_error(s, arg->line, arg->col, 1, "Type Mismatch", type_mismatch_detail(pt, at));
        check_implicit_conversion(s, pt, arg);
    }
    check_call_safety(s, std->safety, invoke->line, invoke->col, 1);

    ExprList call_args = invoke->v.invoke.args;
    NameList call_arg_names = invoke->v.invoke.arg_names;
    invoke->kind = EXPR_CALL;
    invoke->v.call.name = std->name ? std->name : "";
    invoke->v.call.args = call_args;
    invoke->v.call.arg_names = call_arg_names;
    invoke->v.call.builtin_id = (int)std->kind;
    invoke->type = std->ret_type;
    return invoke->type;
}

static void check_call_safety(Sema *s, Safety callee, int line, int col, int len)
{
    Safety caller = SAFETY_SAFE;
    if (s->current_method) caller = s->current_method->safety;
    else if (s->current) caller = s->current->safety;
    if (caller == SAFETY_SAFE && callee == SAFETY_UNSAFE)
        sema_error(s, line, col, len, "Unsafe Call", "Safe function cannot call Unsafe");
}

static void check_ptr_safety(Sema *s, int line, int col, int len, const char *detail)
{
    Safety caller = SAFETY_SAFE;
    if (s->current_method) caller = s->current_method->safety;
    else if (s->current) caller = s->current->safety;
    if (caller == SAFETY_SAFE)
        sema_error(s, line, col, len, "Unsafe Pointer", detail);
}

static void check_int_to_ptr_safety(Sema *s, Type dst, Type src, Expr *expr)
{
    if (!expr) return;
    if (dst.kind == TY_PTR && is_integer_kind(src.kind))
        check_ptr_safety(s, expr->line, expr->col, 1, "Safe function cannot cast integer to pointer");
}

static bool is_lvalue_expr(const Expr *e)
{
    if (!e) return false;
    if (e->kind == EXPR_VAR || e->kind == EXPR_MEMBER || e->kind == EXPR_INDEX)
        return true;
    if (e->kind == EXPR_UNARY && e->v.unary.op == TOK_STAR)
        return true;
    return false;
}

static Type sema_expr(Sema *s, Expr *e);
static void sema_stmt(Sema *s, Stmt *st);
static bool stmt_guarantees_return(Stmt *st);

static void rewrite_expr_to_property_call(Expr *e, Expr *recv, const char *method_name, Expr *value)
{
    ExprList args = {0};
    NameList arg_names = {0};
    TypeList type_args = {0};
    if (value)
        exprlist_push(&args, value);

    e->kind = EXPR_MEMBER_CALL;
    e->v.member_call.recv = recv;
    e->v.member_call.name = method_name;
    e->v.member_call.args = args;
    e->v.member_call.arg_names = arg_names;
    e->v.member_call.builtin_id = KN_BUILTIN_NONE;
    e->v.member_call.type_args = type_args;
    e->v.member_call.is_static = 0;
    e->v.member_call.static_type = 0;
    e->v.member_call.method_index = -1;
    e->v.member_call.method_owner = 0;
    e->v.member_call.is_qual_call = 0;
    e->v.member_call.qual_name = 0;
    e->v.member_call.is_property_compound = 0;
    e->v.member_call.bound_index_receiver = 0;
}

static int sema_try_current_class_field_expr(Sema *s, Expr *e, Type *out_type);

static int sema_try_current_class_property_expr(Sema *s, Expr *e, Type *out_type)
{
    if (out_type) *out_type = type_make(TY_UNKNOWN);
    if (!s || !e || e->kind != EXPR_VAR || !s->current_class || !e->v.var.name || name_has_dot(e->v.var.name))
        return 0;

    ClassDecl *owner = 0;
    int midx = -1;
    Method *m = find_property_getter_hierarchy(s, s->current_class, e->v.var.name,
                                               s->current_is_static, &owner, &midx);
    if (!m)
        return 0;

    Expr *recv = new_expr(s->current_is_static ? EXPR_VAR : EXPR_THIS, e->line, e->col);
    if (s->current_is_static)
        recv->v.var.name = owner ? owner->name : s->current_class->name;

    rewrite_expr_to_property_call(e, recv, property_getter_name(e->v.var.name), 0);
    if (out_type) *out_type = sema_expr(s, e);
    return 1;
}

static int sema_try_rewrite_property_member_expr(Sema *s, Expr *e, Type *out_type)
{
    if (out_type) *out_type = type_make(TY_UNKNOWN);
    if (!s || !e || e->kind != EXPR_MEMBER || !e->v.member.recv || !e->v.member.name)
        return 0;

    Expr *recv = e->v.member.recv;
    if (recv->kind == EXPR_VAR && !scope_find(s->scope, recv->v.var.name))
    {
        Type implicit_recv = type_make(TY_UNKNOWN);
        if (sema_try_current_class_field_expr(s, recv, &implicit_recv))
        {
            if (recv->kind == EXPR_VAR)
                return 0;
        }
        else
        {
            const char *qname = build_qualified_call_name(s, recv, e->v.member.name);
            if (qname)
            {
                const char *last = 0;
                for (const char *p = qname; *p; p++)
                    if (*p == '.') last = p;
                if (last && last != qname)
                {
                    size_t mlen = (size_t)(last - qname);
                    char *mod = (char *)kn_malloc(mlen + 1);
                    if (mod)
                    {
                        kn_memcpy(mod, qname, mlen);
                        mod[mlen] = 0;
                        const char *fname = last + 1;
                        ClassDecl *qc = find_visible_class(s, mod);
                        if (qc && find_property_getter_hierarchy(s, qc, fname, 1, 0, 0))
                        {
                            rewrite_expr_to_property_call(e, recv, property_getter_name(fname), 0);
                            if (out_type) *out_type = sema_expr(s, e);
                            return 1;
                        }
                    }
                }
            }
            return 0;
        }
    }

    /* If recv forms a qualified module/type chain (root not in local scope),
       skip — the caller's EXPR_MEMBER handler resolves enums, static fields, etc. */
    if (recv->kind == EXPR_MEMBER)
    {
        const char *q = build_qualified_call_name(s, recv, 0);
        if (q) return 0;
    }

    Type rt = sema_expr(s, recv);
    if (rt.kind != TY_CLASS)
        return 0;

    Method *getter = find_instance_accessor(s, rt.name, e->v.member.name, false, NULL, NULL);
    if (!getter) return 0;
    rewrite_expr_to_property_call(e, recv, getter->name, 0);
    if (out_type) *out_type = sema_expr(s, e);
    return 1;
}

static int sema_try_rewrite_property_assign_expr(Sema *s, Expr *e, Type *out_type)
{
    if (out_type) *out_type = type_make(TY_UNKNOWN);
    if (!s || !e || e->kind != EXPR_ASSIGN || !e->v.assign.target)
        return 0;

    Expr *value = e->v.assign.value;
    Expr *target = e->v.assign.target;

    if (target->kind == EXPR_VAR)
    {
        if (!s->current_class || !target->v.var.name || name_has_dot(target->v.var.name) ||
            scope_find(s->scope, target->v.var.name))
            return 0;
        if (!find_property_setter_hierarchy(s, s->current_class, target->v.var.name,
                                            s->current_is_static, 0, 0))
            return 0;

        Expr *recv = new_expr(s->current_is_static ? EXPR_VAR : EXPR_THIS, e->line, e->col);
        if (s->current_is_static)
            recv->v.var.name = s->current_class->name;
        rewrite_expr_to_property_call(e, recv, property_setter_name(target->v.var.name), value);
        if (out_type) *out_type = sema_expr(s, e);
        return 1;
    }

    if (target->kind != EXPR_MEMBER || !target->v.member.recv || !target->v.member.name)
        return 0;

    Expr *recv = target->v.member.recv;
    if (recv->kind == EXPR_VAR && !scope_find(s->scope, recv->v.var.name))
    {
        Type implicit_recv = type_make(TY_UNKNOWN);
        if (sema_try_current_class_field_expr(s, recv, &implicit_recv))
        {
            if (recv->kind == EXPR_VAR)
                return 0;
        }
        else
        {
            const char *qname = build_qualified_call_name(s, recv, target->v.member.name);
            if (qname)
            {
                const char *last = 0;
                for (const char *p = qname; *p; p++)
                    if (*p == '.') last = p;
                if (last && last != qname)
                {
                    size_t mlen = (size_t)(last - qname);
                    char *mod = (char *)kn_malloc(mlen + 1);
                    if (mod)
                    {
                        kn_memcpy(mod, qname, mlen);
                        mod[mlen] = 0;
                        const char *fname = last + 1;
                        ClassDecl *qc = find_visible_class(s, mod);
                        if (qc && find_property_setter_hierarchy(s, qc, fname, 1, 0, 0))
                        {
                            rewrite_expr_to_property_call(e, recv, property_setter_name(fname), value);
                            if (out_type) *out_type = sema_expr(s, e);
                            return 1;
                        }
                    }
                }
            }
            return 0;
        }
    }

    /* If recv forms a qualified module/type chain (root not in local scope),
       skip — the caller handles static/enum paths. */
    if (recv->kind == EXPR_MEMBER)
    {
        const char *q = build_qualified_call_name(s, recv, 0);
        if (q) return 0;
    }

    Type rt = sema_expr(s, recv);
    if (rt.kind != TY_CLASS)
        return 0;

    Method *setter = find_instance_accessor(s, rt.name, target->v.member.name, true, NULL, NULL);
    if (!setter) return 0;
    int is_compound = e->v.assign.is_compound;
    rewrite_expr_to_property_call(e, recv, setter->name, value);
    /* A compound setter's sole argument is getter(receiver) op rhs. Backends
       must bind receiver once and reuse it for that getter and the setter. */
    e->v.member_call.is_property_compound = is_compound;
    if (out_type) *out_type = sema_expr(s, e);
    return 1;
}

static int if_pattern_binding_active(Stmt *st)
{
    return st && st->kind == ST_IF && st->v.ifs.pattern_name && st->v.ifs.pattern_name[0] &&
           st->v.ifs.cond && st->v.ifs.cond->kind == EXPR_IS;
}

static void sema_if_then_branch(Sema *s, Stmt *st)
{
    if (!s || !st || !st->v.ifs.then_s)
        return;
    if (!if_pattern_binding_active(st))
    {
        sema_stmt(s, st->v.ifs.then_s);
        return;
    }

    Scope sc;
    sc.vars = 0;
    sc.parent = s->scope;
    s->scope = &sc;
    scope_add(s, s->scope, st->v.ifs.pattern_name, st->v.ifs.cond->v.is_expr.target, 0,
              st->v.ifs.pattern_line > 0 ? st->v.ifs.pattern_line : st->line,
              st->v.ifs.pattern_col > 0 ? st->v.ifs.pattern_col : st->col,
              st->v.ifs.cond->v.is_expr.expr);
    sema_stmt(s, st->v.ifs.then_s);
    warn_unused_scope(s, &sc);
    s->scope = sc.parent;
}

static int current_class_has_method_named(Sema *s, const char *name, int is_static)
{
    if (!s || !s->current_class || !name) return 0;
    for (ClassDecl *cur = s->current_class; cur; )
    {
        for (int i = 0; i < cur->methods.count; i++)
        {
            Method *m = &cur->methods.items[i];
            if (m->is_constructor) continue;
            if (m->is_static != is_static) continue;
            if (kn_strcmp(m->name, name) == 0)
                return 1;
        }
        if (!cur->base) break;
        cur = find_class(s, cur->base);
    }
    return 0;
}

static const char *builtin_std_module_alias(const char *alias)
{
    if (!alias) return 0;
    if (kn_strcmp(alias, "dict") == 0)
        return "IO.Collection.dict";
    if (kn_strcmp(alias, "list") == 0)
        return "IO.Collection.list";
    if (kn_strcmp(alias, "set") == 0)
        return "IO.Collection.set";
    return 0;
}

// A Unit variable and an accessible member cannot silently hide one
// another. A nearer lexical binding, including a parameter, still wins.
static VarSym *resolve_value_name(Sema *s, Expr *e)
{
    const char *name=e->v.var.name;
    if (e->unit_global) return scope_find(s->global_scope,name);
    VarSym *var=scope_find(s->scope,name);
    if (!var || !s->current_class || scope_find(s->global_scope,name)!=var) return var;
    ClassDecl *owner=0;
    Field *field=find_field_hierarchy(s,s->current_class,name,&owner,0);
    int clash=field && (field->is_static || !s->current_is_static) &&
              (owner==s->current_class || field->access!=ACC_PRIVATE);
    if (!field) {
        Method *accessor=find_property_getter_hierarchy(s,s->current_class,name,s->current_is_static,&owner,0);
        if (!accessor) accessor=find_property_setter_hierarchy(s,s->current_class,name,s->current_is_static,&owner,0);
        clash=accessor && (owner==s->current_class || accessor->access!=ACC_PRIVATE);
    }
    if (clash)
        sema_error(s,e->line,e->col,1,"Ambiguous Name","Qualify the member or the Unit variable explicitly");
    e->unit_global=1;
    return var;
}

static int sema_try_current_class_field_expr(Sema *s, Expr *e, Type *out_type)
{
    if (out_type) *out_type = type_make(TY_UNKNOWN);
    if (!s || !e || e->kind != EXPR_VAR || !s->current_class || !e->v.var.name || name_has_dot(e->v.var.name))
        return 0;

    ClassDecl *owner = 0;
    int fidx = -1;
    Field *f = find_field_hierarchy(s, s->current_class, e->v.var.name, &owner, &fidx);
    if (!f)
        return sema_try_current_class_property_expr(s, e, out_type);

    check_access(s, owner ? owner : s->current_class, f->access, e->line, e->col);
    if (f->is_static)
    {
        Expr *recv = new_expr(EXPR_VAR, e->line, e->col);
        recv->v.var.name = owner ? owner->name : s->current_class->name;
        recv->type = type_class(owner ? class_qname(owner) : class_qname(s->current_class));
        const char *field_name = e->v.var.name;
        e->kind = EXPR_MEMBER;
        e->v.member.recv = recv;
        e->v.member.name = field_name;
        e->v.member.is_static = 1;
        e->v.member.static_type = owner ? class_qname(owner) : class_qname(s->current_class);
        e->v.member.field_index = fidx;
        e->v.member.field_owner = owner ? class_qname(owner) : class_qname(s->current_class);
        e->v.member.is_enum_const = 0;
        e->v.member.enum_value = 0;
        e->v.member.enum_type = 0;
        e->type = f->type;
        if (out_type) *out_type = e->type;
        return 1;
    }

    if (s->current_is_static)
    {
        sema_error(s, e->line, e->col, 1, "Invalid This", "This is not available in static context");
        e->type = type_make(TY_UNKNOWN);
        if (out_type) *out_type = e->type;
        return 1;
    }

    Expr *recv = new_expr(EXPR_THIS, e->line, e->col);
    const char *field_name = e->v.var.name;
    e->kind = EXPR_MEMBER;
    e->v.member.recv = recv;
    e->v.member.name = field_name;
    e->v.member.is_static = 0;
    e->v.member.static_type = 0;
    e->v.member.field_index = fidx;
    e->v.member.field_owner = owner ? class_qname(owner) : class_qname(s->current_class);
    e->v.member.is_enum_const = 0;
    e->v.member.enum_value = 0;
    e->v.member.enum_type = 0;
    e->type = f->type;
    if (out_type) *out_type = e->type;
    return 1;
}

static const char *specialize_call(Sema *s, Expr *site, const char *unit, const char *owner,
                                   const char *name, const ParamList *args, const NameList *names,
                                   TypeList *explicit_types)
{
    KnTemplateBatch *batch = s->metas->templates;
    if (!kn_template_signature(batch, unit, owner, name)) return 0;
    int explicit_count = explicit_types ? explicit_types->count : 0;
    int count = explicit_count ? explicit_count : args->count;
    const char **actual = (const char **)kn_malloc((size_t)(count + 1) * sizeof(char *));
    for (int i = 0; i < count; ++i)
    {
        Type type = explicit_count ? explicit_types->items[i] : args->items[i].type;
        if (explicit_count) validate_type_ref(s, &type, site->line, site->col, 0);
        actual[i] = type.kind == TY_UNKNOWN || type.kind == TY_NULL ? 0 : type_name(type);
    }
    ExprList *arguments = site->kind == EXPR_CALL ? &site->v.call.args : &site->v.member_call.args;
    const char *symbol = kn_template_demand(batch, s->src, unit, owner, name, names, arguments, actual, count,
                                           explicit_count != 0, site->line, site->col);
    kn_free(actual);
    if (symbol && !explicit_count)
    {
        arguments->inferred_template = name;
    }
    if (symbol && explicit_types) explicit_types->count = 0;
    return symbol;
}

static const char *specialize_method(Sema *s, Expr *site, ClassDecl *receiver, const ParamList *args)
{
    const char *name = site->v.member_call.name;
    if (kn_template_revision(s->metas->templates) < 0) return name;
    for (ClassDecl *c = receiver; c; c = c->base ? find_class(s, c->base) : 0)
    {
        const char *symbol = specialize_call(s, site, c->unit, c->name, name, args,
            &site->v.member_call.arg_names, &site->v.member_call.type_args);
        if (symbol) return site->v.member_call.name = symbol;
    }
    return name;
}

static int sema_try_current_class_method_call(Sema *s, Expr *e, Type *out_type)
{
    if (out_type) *out_type = type_make(TY_UNKNOWN);
    if (!s || !e || e->kind != EXPR_CALL || !s->current_class || !e->v.call.name || name_has_dot(e->v.call.name))
        return 0;
    ParamList args = {0};
    args.count = e->v.call.args.count;
    args.cap = e->v.call.args.count;
    if (args.count > 0)
    {
        args.items = (Param *)kn_malloc(sizeof(Param) * (size_t)args.count);
        for (int i = 0; i < args.count; i++)
        {
            Type at = sema_expr(s, e->v.call.args.items[i]);
            args.items[i].type = at;
            args.items[i].name = "";
            args.items[i].src = s->src;
        }
    }

    ClassDecl *owner = 0;
    int midx = -1;
    int ambiguous = 0;
    Method *m = find_method_hierarchy_call(s, s->current_class, e->v.call.name,
                                           &e->v.call.args, &e->v.call.arg_names,
                                           &args, s->current_is_static, &owner, &midx, &ambiguous);
    if (ambiguous)
    {
        sema_error(s, e->line, e->col, 1, "Ambiguous Method", "Multiple overloaded methods match this call");
        e->type = type_make(TY_UNKNOWN);
        if (out_type) *out_type = e->type;
        return 1;
    }
    if (!m)
    {
        if (!current_class_has_method_named(s, e->v.call.name, s->current_is_static))
            return 0;
        if (e->v.call.type_args.count > 0)
            sema_error(s, e->line, e->col, 1, "Unsupported Generic Method", "Generic methods are not supported");
        sema_error(s, e->line, e->col, 1, "Unknown Method",
                   s->current_is_static ? "Static method not found" : "Method not found");
        e->type = type_make(TY_UNKNOWN);
        if (out_type) *out_type = e->type;
        return 1;
    }

    if (e->v.call.type_args.count > 0)
        sema_error(s, e->line, e->col, 1, "Unsupported Generic Method", "Generic methods are not supported");

    {
        const char **param_names = alloc_param_names_from_paramlist(&m->params);
        (void)prepare_call_args(s, e->line, e->col, &e->v.call.args, &e->v.call.arg_names,
                                &args, m->is_variadic, m->params.items, m->params.count,
                                param_names, m->name, 1, 1);
        retype_prepared_args(s, &e->v.call.args, &args, m->params.items, m->params.count,
                             "Default literal requires parameter type");
        if (param_names) kn_free((void *)param_names);
    }
    check_access(s, owner, m->access, e->line, e->col);
    check_call_safety(s, m->safety, e->line, e->col, 1);

    Expr *recv = new_expr(s->current_is_static ? EXPR_VAR : EXPR_THIS, e->line, e->col);
    if (s->current_is_static)
        recv->v.var.name = s->current_class->name;

    const char *name = e->v.call.name;
    ExprList call_args = e->v.call.args;
    NameList arg_names = e->v.call.arg_names;
    TypeList type_args = e->v.call.type_args;

    e->kind = EXPR_MEMBER_CALL;
    e->v.member_call.recv = recv;
    e->v.member_call.name = name;
    e->v.member_call.args = call_args;
    e->v.member_call.arg_names = arg_names;
    e->v.member_call.type_args = type_args;
    e->v.member_call.builtin_id = KN_BUILTIN_NONE;
    e->v.member_call.is_static = s->current_is_static ? 1 : 0;
    e->v.member_call.static_type = s->current_is_static ? class_qname(s->current_class) : 0;
    e->v.member_call.method_index = midx;
    e->v.member_call.method_owner = owner ? class_qname(owner) : class_qname(s->current_class);
    e->v.member_call.is_qual_call = 0;
    e->v.member_call.qual_name = 0;
    e->v.member_call.is_property_compound = 0;
    e->type = m->ret_type;
    if (out_type) *out_type = e->type;
    return 1;
}

static void lower_member_builtin_to_call(Expr *e)
{
    (void)e;
}

static Type sema_array_literal(Sema *s, Expr *e, Type expected_elem, bool has_expected)
{
    int count = e->v.array.items.count;
    Type elem = type_make(TY_UNKNOWN);
    if (has_expected) elem = expected_elem;
    int saw_untyped_default = 0;

    for (int i = 0; i < count; i++)
    {
        Expr *item = e->v.array.items.items[i];
        Type it;
        if (item && item->is_expansion && e->v.array.variadic_pack)
        {
            if (kn_std_get_profile() != KN_STD_PROFILE_HOSTED)
                sema_error(s, item->line, item->col, 1, "Invalid Expand", "Expand needs hosted array storage");
            Type array = item->type.kind == TY_UNKNOWN ? sema_expr(s, item) : item->type;
            if (has_expected && item->kind == EXPR_ARRAY && item->v.array.items.count == 0)
                array = item->type = type_array_of(expected_elem, 0);
            if (array.kind != TY_ARRAY)
                sema_error(s, item->line, item->col, 1, "Invalid Expand", "Expected an array after Expand");
            else if (has_expected && !expansion_matches(expected_elem, array))
                sema_error(s, item->line, item->col, 1, "Invalid Expand",
                           "Array element type does not match the variadic parameter");
            if (!has_expected && elem.kind == TY_UNKNOWN && array.kind == TY_ARRAY)
                elem = type_immediate_elem(array);
            continue;
        }
        if (item && (item->kind == EXPR_DEFAULT && !item->typed_default) && has_expected)
        {
            bind_default_literal_type(s, item, expected_elem, "Default literal requires array element type");
            it = item->type;
        }
        else if (item && item->kind == EXPR_ARRAY && has_expected && elem.kind == TY_ARRAY)
        {
            it = sema_expr_with_expected(s, item, elem, "Array element type");
        }
        else if (item && item->type.kind != TY_UNKNOWN)
        {
            // Calls can be wrapped into a synthetic array by [Variadic] lowering after
            // their semantic result is already known. Reusing that result keeps
            // argument preparation idempotent and avoids packing the same call twice.
            it = item->type;
        }
        else
        {
            Type contextual = has_expected ? expected_elem : elem;
            if (item && item->kind == EXPR_ARRAY && contextual.kind == TY_ARRAY)
                it = sema_expr_with_expected(s, item, contextual, "Array element type");
            else if (contextual.kind != TY_UNKNOWN)
                it = sema_expr_with_expected(s, item, contextual, "Default literal requires array element type");
            else
                it = sema_expr(s, item);
        }
        if (has_expected && item && (expected_elem.kind == TY_CLASS || expected_elem.kind == TY_STRING))
            check_implicit_conversion(s, expected_elem, item);
        if (item && (item->kind == EXPR_DEFAULT && !item->typed_default) && !has_expected && elem.kind == TY_UNKNOWN)
        {
            saw_untyped_default = 1;
            continue;
        }
        if (item && (item->kind == EXPR_DEFAULT && !item->typed_default) && elem.kind != TY_UNKNOWN)
        {
            item->type = elem;
            it = item->type;
        }
        if (elem.kind == TY_UNKNOWN)
        {
            elem = it;
            if (!has_expected && elem.kind == TY_ARRAY)
                elem = type_unsized_array_shape(elem);
        }
        else if (!type_assignable(s, elem, it))
        {
            sema_error(s, item->line, item->col, 1, "Type Mismatch", type_mismatch_detail(elem, it));
        }
    }
    if (elem.kind == TY_UNKNOWN)
    {
        if (has_expected)
            elem = expected_elem;
    }
    if (elem.kind != TY_UNKNOWN)
    {
        for (int i = 0; i < count; i++)
            if (e->v.array.items.items[i] && (e->v.array.items.items[i]->kind == EXPR_DEFAULT && !e->v.array.items.items[i]->typed_default))
                e->v.array.items.items[i]->type = elem;
    }
    else if (saw_untyped_default)
    {
        sema_error(s, e->line, e->col, 1, "Default Literal", "Default literal requires array element type");
    }
    Type out = type_array_of(elem, e->v.array.has_expansion ? -1 : (int64_t)count);
    e->type = out;
    return out;
}

static Type sema_package_literal(Sema *s, Expr *e, Type expected, bool has_expected)
{
    int count = e->v.package.items.count;
    Type *items = 0;
    Type out = type_make(TY_UNKNOWN);
    if (count <= 0)
    {
        sema_error(s, e->line, e->col, 1, "Invalid Package Literal", "Empty Package literal is not supported");
        e->type = out;
        return out;
    }
    if (has_expected && expected.kind != TY_PACKAGE)
        has_expected = false;
    if (has_expected && expected.package_count != count)
        sema_error(s, e->line, e->col, 1, "Package Element Count", "Package literal element count does not match target type");

    items = (Type *)kn_malloc(sizeof(Type) * (size_t)count);
    if (!items)
        kn_die("out of memory");
    for (int i = 0; i < count; i++)
    {
        Expr *item = e->v.package.items.items[i];
        Type target = (has_expected && i < expected.package_count) ? expected.package_elems[i] : type_make(TY_UNKNOWN);
        Type it;
        if (has_expected && i < expected.package_count)
        {
            if (item && (item->kind == EXPR_DEFAULT && !item->typed_default))
                bind_default_literal_type(s, item, target, "Default literal requires Package element type");
            it = sema_expr_with_expected(s, item, target, "Default literal requires Package element type");
            if (!type_assignable(s, target, it))
                sema_error(s, item ? item->line : e->line, item ? item->col : e->col, 1,
                           "Type Mismatch", type_mismatch_detail(target, it));
            check_implicit_conversion(s, target, item);
            items[i] = target;
        }
        else
        {
            it = sema_expr(s, item);
            if (it.kind == TY_VOID || it.kind == TY_UNKNOWN)
                sema_error(s, item ? item->line : e->line, item ? item->col : e->col, 1,
                           "Invalid Package Element", "Package element type is not valid");
            items[i] = it;
        }
    }

    out = has_expected ? type_clone(expected) : type_package_of(items, count);
    e->type = out;
    return out;
}

static int type_is_collection_dict(Type t)
{
    return t.kind == TY_CLASS && t.name && kn_strcmp(t.name, "IO.Collection.dict") == 0;
}

static Type sema_dict_literal(Sema *s, Expr *e)
{
    int count = e->v.dict.keys.count;
    for (int i = 0; i < count; i++)
    {
        Expr *key = e->v.dict.keys.items[i];
        Expr *value = e->v.dict.values.items[i];
        Type kt = sema_expr_with_expected(s, key, type_make(TY_STRING), "Dict literal keys must be string");
        if (!type_assignable(s, type_make(TY_STRING), kt))
            sema_error(s, key->line, key->col, 1, "Type Mismatch", type_mismatch_detail(type_make(TY_STRING), kt));
        (void)sema_expr(s, value);
    }
    e->type = type_class("IO.Collection.dict");
    return e->type;
}

static Type sema_expr_with_expected(Sema *s, Expr *e, Type expected, const char *detail)
{
    if (!e)
        return type_make(TY_UNKNOWN);
    if ((e->kind == EXPR_DEFAULT && !e->typed_default))
    {
        bind_default_literal_type(s, e, expected, detail);
        return e->type;
    }
    if (e->kind == EXPR_ARRAY && expected.kind == TY_ARRAY)
    {
        Type elem = type_immediate_elem(expected);
        Type lit = sema_array_literal(s, e, elem, true);
        if (expected.array_len >= 0 && lit.array_len <= expected.array_len)
            bind_array_storage(e, expected);
        return e->type;
    }
    if (e->kind == EXPR_PACKAGE && expected.kind == TY_PACKAGE)
        return sema_package_literal(s, e, expected, true);
    if (e->kind == EXPR_ARRAY && e->v.array.items.count == 0 && type_is_collection_dict(expected))
    {
        e->kind = EXPR_DICT;
        e->v.dict.keys.items = 0;
        e->v.dict.keys.count = 0;
        e->v.dict.keys.cap = 0;
        e->v.dict.values.items = 0;
        e->v.dict.values.count = 0;
        e->v.dict.values.cap = 0;
        e->type = expected;
        return expected;
    }
    Type source = sema_expr(s, e);
    // Reuse ordinary literal padding only when the context supplies a larger bound.
    if (e->kind == EXPR_CHARACTERS && e->character_prefix && expected.kind == TY_ARRAY &&
        type_immediate_elem(expected).kind == TY_CHAR && expected.array_len > e->v.str_val.len)
    {
        int n = e->v.str_val.len;
        const char *bytes = e->v.str_val.ptr;
        e->kind = EXPR_ARRAY;
        kn_memset(&e->v.array, 0, sizeof(e->v.array));
        for (int i = 0; i < n; ++i)
        {
            Expr *ch = new_expr(EXPR_CHAR, e->line, e->col);
            ch->type = type_make(TY_CHAR);
            ch->v.int_val = (unsigned char)bytes[i];
            exprlist_push(&e->v.array.items, ch);
        }
        return e->type = expected;
    }
    if (expected.callable == 1 && source.callable == 2 && type_assignable(s, expected, source))
        return e->type = expected;
    if (source.kind == TY_ANY && expected.kind != TY_ANY && type_assignable(s, expected, source))
        e->implicit_unbox = expected.kind;
    return source;
}

static void retype_prepared_args(Sema *s, ExprList *args, ParamList *typed_args,
                                 const Param *params, int param_count, const char *detail)
{
    if (!s || !args || !typed_args || !params)
        return;
    int count = args->count;
    if (typed_args->count < count)
        count = typed_args->count;
    if (param_count < count)
        count = param_count;
    for (int i = 0; i < count; i++)
    {
        if (s->strict_null && args->items[i] && !params[i].type.nullable &&
            (params[i].type.kind == TY_STRING || params[i].type.kind == TY_CLASS))
            args->items[i]->requires_non_null = 1;
        if (typed_args->items[i].materialized_default && args->items[i] && args->items[i]->type.kind != TY_UNKNOWN)
        {
            typed_args->items[i].type = args->items[i]->type;
            typed_args->items[i].name = "";
            continue;
        }
        typed_args->items[i].type = sema_expr_with_expected(s, args->items[i], params[i].type, detail);
        typed_args->items[i].name = "";
        typed_args->items[i].src = s->src;
        typed_args->items[i].materialized_default = 0;
    }
}

