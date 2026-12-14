// Internal sema fragment: expression analysis

static bool sema_lower_info_string_const(Expr *e, const char *value)
{
    if (!e || !value) return false;
    e->kind = EXPR_STRING;
    e->v.str_val.ptr = value;
    e->v.str_val.len = (int)kn_strlen(value);
    e->type = type_make(TY_STRING);
    return true;
}

static bool sema_lower_info_int_const(Expr *e, int64_t value)
{
    if (!e) return false;
    e->kind = EXPR_INT;
    e->v.int_val = value;
    e->type = type_make(TY_INT);
    return true;
}

static bool sema_lower_info_bool_const(Expr *e, int value)
{
    if (!e) return false;
    e->kind = EXPR_BOOL;
    e->v.int_val = value ? 1 : 0;
    e->type = type_make(TY_BOOL);
    return true;
}

static bool sema_try_lower_target_or_host_constant(Sema *s, Expr *e, const char *qname)
{
    if (!s || !e || !qname || !qname[0])
        return false;

    if (kn_strcmp(qname, "IO.Target") == 0 ||
        kn_strcmp(qname, "IO.Target.Current") == 0 ||
        kn_strcmp(qname, "IO.Target.OS") == 0 ||
        kn_strcmp(qname, "IO.Target.OS.Current") == 0)
        return sema_lower_info_int_const(e, sema_target_os_value(s));
    if (kn_strcmp(qname, "IO.Target.Windows") == 0 || kn_strcmp(qname, "IO.Target.OS.Windows") == 0)
        return sema_lower_info_int_const(e, KN_INFO_OS_WINDOWS);
    if (kn_strcmp(qname, "IO.Target.Linux") == 0 || kn_strcmp(qname, "IO.Target.OS.Linux") == 0)
        return sema_lower_info_int_const(e, KN_INFO_OS_LINUX);
    if (kn_strcmp(qname, "IO.Target.MacOS") == 0 || kn_strcmp(qname, "IO.Target.OS.MacOS") == 0)
        return sema_lower_info_int_const(e, KN_INFO_OS_MACOS);
    if (kn_strcmp(qname, "IO.Target.Unknown") == 0 || kn_strcmp(qname, "IO.Target.OS.Unknown") == 0)
        return sema_lower_info_int_const(e, KN_INFO_OS_UNKNOWN);

    if (kn_strcmp(qname, "IO.Target.Arch") == 0 || kn_strcmp(qname, "IO.Target.Arch.Current") == 0)
        return sema_lower_info_int_const(e, sema_target_arch_value(s));
    if (kn_strcmp(qname, "IO.Target.X86") == 0 || kn_strcmp(qname, "IO.Target.Arch.X86") == 0)
        return sema_lower_info_int_const(e, KN_INFO_ARCH_X86);
    if (kn_strcmp(qname, "IO.Target.X64") == 0 || kn_strcmp(qname, "IO.Target.Arch.X64") == 0)
        return sema_lower_info_int_const(e, KN_INFO_ARCH_X64);
    if (kn_strcmp(qname, "IO.Target.Arm64") == 0 || kn_strcmp(qname, "IO.Target.Arch.Arm64") == 0)
        return sema_lower_info_int_const(e, KN_INFO_ARCH_ARM64);
    if (kn_strcmp(qname, "IO.Target.Arch.Unknown") == 0)
        return sema_lower_info_int_const(e, KN_INFO_ARCH_UNKNOWN);

    if (kn_strcmp(qname, "IO.Target.Env") == 0 || kn_strcmp(qname, "IO.Target.Env.Current") == 0)
        return sema_lower_info_int_const(e, sema_target_env_value(s));
    if (kn_strcmp(qname, "IO.Target.Hosted") == 0 || kn_strcmp(qname, "IO.Target.Env.Hosted") == 0)
        return sema_lower_info_int_const(e, KN_INFO_ENV_HOSTED);
    if (kn_strcmp(qname, "IO.Target.Freestanding") == 0 || kn_strcmp(qname, "IO.Target.Env.Freestanding") == 0)
        return sema_lower_info_int_const(e, KN_INFO_ENV_FREESTANDING);
    if (kn_strcmp(qname, "IO.Target.Env.Unknown") == 0)
        return sema_lower_info_int_const(e, KN_INFO_ENV_UNKNOWN);

    if (kn_strcmp(qname, "IO.Target.PointerBits") == 0)
        return sema_lower_info_int_const(e, sema_target_pointer_bits_value(s));
    if (kn_strcmp(qname, "IO.Target.PathSeparator") == 0)
        return sema_lower_info_string_const(e, sema_target_path_separator(s));
    if (kn_strcmp(qname, "IO.Target.NewLine") == 0)
        return sema_lower_info_string_const(e, sema_target_new_line(s));
    if (kn_strcmp(qname, "IO.Target.ExeSuffix") == 0)
        return sema_lower_info_string_const(e, sema_target_exe_suffix(s));
    if (kn_strcmp(qname, "IO.Target.ObjectSuffix") == 0)
        return sema_lower_info_string_const(e, sema_target_object_suffix(s));
    if (kn_strcmp(qname, "IO.Target.DynamicLibrarySuffix") == 0)
        return sema_lower_info_string_const(e, sema_target_dynamic_library_suffix(s));
    if (kn_strcmp(qname, "IO.Target.StaticLibrarySuffix") == 0)
        return sema_lower_info_string_const(e, sema_target_static_library_suffix(s));

    if (kn_strcmp(qname, "IO.Host") == 0 ||
        kn_strcmp(qname, "IO.Host.Current") == 0 ||
        kn_strcmp(qname, "IO.Host.OS") == 0 ||
        kn_strcmp(qname, "IO.Host.OS.Current") == 0)
        return sema_lower_info_int_const(e, sema_host_os_value(s));
    if (kn_strcmp(qname, "IO.Host.Windows") == 0 || kn_strcmp(qname, "IO.Host.OS.Windows") == 0)
        return sema_lower_info_int_const(e, KN_INFO_OS_WINDOWS);
    if (kn_strcmp(qname, "IO.Host.Linux") == 0 || kn_strcmp(qname, "IO.Host.OS.Linux") == 0)
        return sema_lower_info_int_const(e, KN_INFO_OS_LINUX);
    if (kn_strcmp(qname, "IO.Host.MacOS") == 0 || kn_strcmp(qname, "IO.Host.OS.MacOS") == 0)
        return sema_lower_info_int_const(e, KN_INFO_OS_MACOS);
    if (kn_strcmp(qname, "IO.Host.Unknown") == 0 || kn_strcmp(qname, "IO.Host.OS.Unknown") == 0)
        return sema_lower_info_int_const(e, KN_INFO_OS_UNKNOWN);

    if (kn_strcmp(qname, "IO.Host.Arch") == 0 || kn_strcmp(qname, "IO.Host.Arch.Current") == 0)
        return sema_lower_info_int_const(e, sema_host_arch_value(s));
    if (kn_strcmp(qname, "IO.Host.X86") == 0 || kn_strcmp(qname, "IO.Host.Arch.X86") == 0)
        return sema_lower_info_int_const(e, KN_INFO_ARCH_X86);
    if (kn_strcmp(qname, "IO.Host.X64") == 0 || kn_strcmp(qname, "IO.Host.Arch.X64") == 0)
        return sema_lower_info_int_const(e, KN_INFO_ARCH_X64);
    if (kn_strcmp(qname, "IO.Host.Arm64") == 0 || kn_strcmp(qname, "IO.Host.Arch.Arm64") == 0)
        return sema_lower_info_int_const(e, KN_INFO_ARCH_ARM64);
    if (kn_strcmp(qname, "IO.Host.Arch.Unknown") == 0)
        return sema_lower_info_int_const(e, KN_INFO_ARCH_UNKNOWN);

    if (kn_strcmp(qname, "IO.Host.Env") == 0 || kn_strcmp(qname, "IO.Host.Env.Current") == 0)
        return sema_lower_info_int_const(e, sema_host_env_value(s));
    if (kn_strcmp(qname, "IO.Host.Hosted") == 0 || kn_strcmp(qname, "IO.Host.Env.Hosted") == 0)
        return sema_lower_info_int_const(e, KN_INFO_ENV_HOSTED);
    if (kn_strcmp(qname, "IO.Host.Freestanding") == 0 || kn_strcmp(qname, "IO.Host.Env.Freestanding") == 0)
        return sema_lower_info_int_const(e, KN_INFO_ENV_FREESTANDING);
    if (kn_strcmp(qname, "IO.Host.Env.Unknown") == 0)
        return sema_lower_info_int_const(e, KN_INFO_ENV_UNKNOWN);

    if (kn_strcmp(qname, "IO.Host.PointerBits") == 0)
        return sema_lower_info_int_const(e, sema_host_pointer_bits_value(s));
    if (kn_strcmp(qname, "IO.Host.PathSeparator") == 0)
        return sema_lower_info_string_const(e, sema_host_path_separator(s));
    if (kn_strcmp(qname, "IO.Host.NewLine") == 0)
        return sema_lower_info_string_const(e, sema_host_new_line(s));
    if (kn_strcmp(qname, "IO.Host.ExeSuffix") == 0)
        return sema_lower_info_string_const(e, sema_host_exe_suffix(s));
    if (kn_strcmp(qname, "IO.Host.ObjectSuffix") == 0)
        return sema_lower_info_string_const(e, sema_host_object_suffix(s));
    if (kn_strcmp(qname, "IO.Host.DynamicLibrarySuffix") == 0)
        return sema_lower_info_string_const(e, sema_host_dynamic_library_suffix(s));
    if (kn_strcmp(qname, "IO.Host.StaticLibrarySuffix") == 0)
        return sema_lower_info_string_const(e, sema_host_static_library_suffix(s));

    // IO.Runtime.*
    if (kn_strcmp(qname, "IO.Runtime") == 0 || kn_strcmp(qname, "IO.Runtime.Current") == 0 ||
        kn_strcmp(qname, "IO.Runtime.Kind") == 0 || kn_strcmp(qname, "IO.Runtime.Kind.Current") == 0)
        return sema_lower_info_int_const(e, s ? s->runtime_backend : KN_INFO_RUNTIME_UNKNOWN);

    if (kn_strcmp(qname, "IO.Runtime.Unknown") == 0 || kn_strcmp(qname, "IO.Runtime.Kind.Unknown") == 0)
        return sema_lower_info_int_const(e, KN_INFO_RUNTIME_UNKNOWN);
    if (kn_strcmp(qname, "IO.Runtime.Native") == 0 || kn_strcmp(qname, "IO.Runtime.Kind.Native") == 0)
        return sema_lower_info_int_const(e, KN_INFO_RUNTIME_NATIVE);
    if (kn_strcmp(qname, "IO.Runtime.VM") == 0 || kn_strcmp(qname, "IO.Runtime.Kind.VM") == 0)
        return sema_lower_info_int_const(e, KN_INFO_RUNTIME_VM);

    if (kn_strcmp(qname, "IO.Runtime.Name") == 0)
    {
        int rb = s ? s->runtime_backend : KN_INFO_RUNTIME_UNKNOWN;
        return sema_lower_info_string_const(e, rb == KN_INFO_RUNTIME_VM ? "Kinal.VM" : "Kinal.Native");
    }

    if (kn_strcmp(qname, "IO.Runtime.IsNative") == 0)
        return sema_lower_info_bool_const(e, s && s->runtime_backend == KN_INFO_RUNTIME_NATIVE);
    if (kn_strcmp(qname, "IO.Runtime.IsVM") == 0)
        return sema_lower_info_bool_const(e, s && s->runtime_backend == KN_INFO_RUNTIME_VM);

    // IO.Version.*
    if (kn_strcmp(qname, "IO.Version.Major") == 0)
        return sema_lower_info_int_const(e, KN_VERSION_MAJOR);
    if (kn_strcmp(qname, "IO.Version.Minor") == 0)
        return sema_lower_info_int_const(e, KN_VERSION_MINOR);
    if (kn_strcmp(qname, "IO.Version.Patch") == 0)
        return sema_lower_info_int_const(e, KN_VERSION_PATCH);
    if (kn_strcmp(qname, "IO.Version") == 0 || kn_strcmp(qname, "IO.Version.String") == 0)
        return sema_lower_info_string_const(e, KN_VERSION_STRING);

    // IO.Version.VM.*
    if (kn_strcmp(qname, "IO.Version.VM") == 0 || kn_strcmp(qname, "IO.Version.VM.String") == 0)
    {
        int rb = s ? s->runtime_backend : KN_INFO_RUNTIME_UNKNOWN;
        return sema_lower_info_string_const(e, rb == KN_INFO_RUNTIME_VM ? KN_VM_VERSION_STRING : "");
    }
    if (kn_strcmp(qname, "IO.Version.VM.Major") == 0)
        return sema_lower_info_int_const(e, s && s->runtime_backend == KN_INFO_RUNTIME_VM ? KN_VM_VERSION_MAJOR : 0);
    if (kn_strcmp(qname, "IO.Version.VM.Minor") == 0)
        return sema_lower_info_int_const(e, s && s->runtime_backend == KN_INFO_RUNTIME_VM ? KN_VM_VERSION_MINOR : 0);
    if (kn_strcmp(qname, "IO.Version.VM.Patch") == 0)
        return sema_lower_info_int_const(e, s && s->runtime_backend == KN_INFO_RUNTIME_VM ? KN_VM_VERSION_PATCH : 0);

    return false;
}

static bool sema_is_in_async(Sema *s)
{
    if (!s) return false;
    if (s->current && s->current->is_async) return true;
    if (s->current_method && s->current_method->is_async) return true;
    return false;
}

static Type sema_mark_async_task_expr(Expr *e, Type result_type)
{
    if (!e) return type_make(TY_UNKNOWN);
    e->type = type_task_of(result_type);
    e->async_result_type = result_type;
    return e->type;
}

static Type sema_expr_impl(Sema *s, Expr *e);

static Type function_signature(Type result, Param *params, int count, int unsafe)
{
    Type type = type_class("IO.Type.Object.Function");
    type.callable = unsafe ? 3 : 2;
    type.sub = (Type *)kn_malloc(sizeof(Type));
    *type.sub = result;
    type.package_count = count;
    if (count) type.package_elems = (Type *)kn_malloc(sizeof(Type) * (size_t)count);
    for (int i = 0; i < count; ++i) type.package_elems[i] = params[i].type;
    return type;
}


static int is_nullable_reference(Type t)
{
    return t.kind == TY_CLASS || t.kind == TY_STRING;
}

// Lower both operators to a conditional. The non-null arm shares the
// receiver node with the test so each backend can reuse its value.
static Type null_guard(Expr *e, Expr *receiver, Expr *present, Expr *fallback, Type type)
{
    e->kind = EXPR_IF;
    e->coalesce = 1;
    e->null_safe = 0;
    e->v.if_expr.cond = receiver;
    e->v.if_expr.then_expr = present;
    e->v.if_expr.else_expr = fallback;
    return e->type = type;
}

static Type sema_coalesce(Sema *s, Expr *e)
{
    Expr *left = e->v.binary.left, *right = e->v.binary.right;
    if (left && left->null_safe) left->null_safe = 2;
    Type lt = sema_expr(s, left), rt = sema_expr(s, right);
    Type result = merge_branch_types(s, e->line, e->col, left, lt, right, rt, "Incompatible fallback type");
    if (left && left->kind == EXPR_IF && left->coalesce && !left->v.if_expr.else_expr && lt.kind != TY_VOID)
        return null_guard(e, left->v.if_expr.cond, left->v.if_expr.then_expr, right, result);
    if (!is_nullable_reference(lt) && lt.kind != TY_NULL)
        sema_error(s, e->line, e->col, 1, "Invalid Null Access", "Expected a reference before ??");
    if (is_nullable_reference(result)) result.nullable = rt.nullable || rt.kind == TY_NULL;
    return null_guard(e, left, left, right, result);
}

// Fold only after normal binding and expansion checks. Never propagate a
// mutable array through a Const binding or erase a checked index failure.
static int text_integer_step(Expr *e, int *budget, int64_t *result)
{
    if (!e || --*budget < 0 || e->type.kind != TY_INT) return 0;
    if (e->kind == EXPR_VAR) return text_integer_step(e->v.var.constant, budget, result);
    if (e->kind == EXPR_INT) { *result = e->v.int_val; return 1; }
    int64_t a, b;
    if (e->kind == EXPR_UNARY && (e->v.unary.op == TOK_MINUS || e->v.unary.op == TOK_PLUS) &&
        text_integer_step(e->v.unary.expr, budget, &a))
    {
        *result = e->v.unary.op == TOK_MINUS ? (int64_t)(0 - (uint64_t)a) : a;
        return 1;
    }
    if (e->kind != EXPR_BINARY || !text_integer_step(e->v.binary.left, budget, &a) ||
        !text_integer_step(e->v.binary.right, budget, &b)) return 0;
    switch (e->v.binary.op)
    {
    case TOK_PLUS: *result = (int64_t)((uint64_t)a + (uint64_t)b); return 1;
    case TOK_MINUS: *result = (int64_t)((uint64_t)a - (uint64_t)b); return 1;
    case TOK_STAR: *result = (int64_t)((uint64_t)a * (uint64_t)b); return 1;
    default: return 0;
    }
}

static int text_integer(Expr *e, int64_t *result)
{
    int budget = 128;
    return text_integer_step(e, &budget, result);
}

static const char *constant_text(Expr *e, char buffer[32])
{
    for (int i = 0; e && i < 64; ++i)
    {
        if (e->kind == EXPR_VAR) e = e->v.var.constant;
        else if (e->kind == EXPR_CAST && e->type.kind == TY_STRING && !e->v.cast.custom_method_owner)
            e = e->v.cast.expr;
        else break;
    }
    if (!e) return NULL;
    if (e->kind == EXPR_STRING) return e->v.str_val.ptr;
    if (e->kind == EXPR_BOOL) return e->v.int_val ? "true" : "false";
    if (e->kind == EXPR_CHAR)
    {
        buffer[0] = (char)e->v.int_val;
        buffer[1] = 0;
        return buffer;
    }
    int64_t number;
    if (!text_integer(e, &number)) return NULL;
    snprintf(buffer, 32, "%lld", (long long)number);
    return buffer;
}

static void fold_text(Sema *s, Expr *e)
{
    if (e->kind == EXPR_VAR)
    {
        e->v.var.constant = NULL;
        VarSym *v = resolve_value_name(s, e);
        if (!v || !v->origin) return;
        if (v->origin->kind == EXPR_CHARACTERS && !e->borrow_bytes)
            v->origin->borrow_bytes = 0;
        if (!v->is_const || v->origin->late_global || v->origin->type.kind != e->type.kind || e->type.kind == TY_ARRAY) return;
        // Check the whole compilation before propagating through an unsafe alias.
        const NameList *addresses = &s->metas->addressed_names;
        for (int i = 0; i < addresses->count; ++i)
            if (kn_strcmp(addresses->items[i], e->v.var.name) == 0) return;
        e->v.var.constant = v->origin;
        return;
    }
    Expr *first = NULL, *arg = NULL;
    int builtin = KN_BUILTIN_NONE;
    if (e->kind == EXPR_BINARY && e->resolved_binary.kind == KN_BINARY_LOWER_STRING_CONCAT)
    {
        first = e->v.binary.left;
        arg = e->v.binary.right;
        builtin = KN_BUILTIN_IO_STRING_CONCAT;
    }
    else if (e->kind == EXPR_INDEX && !e->addressed && e->type.kind == TY_CHAR)
    {
        first = e->v.index.recv;
        arg = e->v.index.index;
        builtin = KN_BUILTIN_STRING_INDEX;
    }
    else if (e->kind == EXPR_MEMBER_CALL || e->kind == EXPR_CALL)
    {
        int member = e->kind == EXPR_MEMBER_CALL;
        builtin = member ? e->v.member_call.builtin_id : e->v.call.builtin_id;
        if (builtin != KN_BUILTIN_IO_STRING_LENGTH && builtin != KN_BUILTIN_IO_STRING_TOCHARS &&
            builtin != KN_BUILTIN_IO_STRING_CONCAT && builtin != KN_BUILTIN_IO_STRING_EQUALS &&
            builtin != KN_BUILTIN_STRING_INDEX && builtin != KN_BUILTIN_ARRAY_LENGTH) return;
        ExprList *args = member ? &e->v.member_call.args : &e->v.call.args;
        int instance = member && !e->v.member_call.is_qual_call && !e->v.member_call.is_static &&
            (e->v.member_call.recv->type.kind == TY_STRING || e->v.member_call.recv->type.kind == TY_ARRAY);
        int offset = instance ? 0 : 1;
        if (args->count < offset || args->count > offset + 1) return;
        first = instance ? e->v.member_call.recv : args->items[0];
        if (args->count > offset) arg = args->items[offset];
    }
    else return;
    char left[32], right[32];
    if (!first) return;
    const char *a = first->kind == EXPR_CHARACTERS ? first->v.str_val.ptr : constant_text(first, left);
    if (!a) return;
    int n = (int)kn_strlen(a);
    if (builtin == KN_BUILTIN_IO_STRING_LENGTH || builtin == KN_BUILTIN_ARRAY_LENGTH)
        sema_lower_info_int_const(e, n);
    else if (builtin == KN_BUILTIN_STRING_INDEX)
    {
        int64_t index;
        if (first->kind == EXPR_CHARACTERS) first->borrow_bytes = 1;
        if (!text_integer(arg, &index) || index < 0 || index >= n) return;
        e->kind = EXPR_CHAR;
        e->v.int_val = (unsigned char)a[index];
    }
    else if (builtin == KN_BUILTIN_IO_STRING_TOCHARS)
    {
        e->kind = EXPR_CHARACTERS;
        if (a == left)
        {
            char *copy = kn_malloc((size_t)n + 1);
            kn_memcpy(copy, a, (size_t)n + 1);
            a = copy;
        }
        e->v.str_val.ptr = a;
        e->v.str_val.len = n;
        e->type = type_array(TY_CHAR, e->character_prefix ? n : -1);
    }
    else
    {
        const char *b = constant_text(arg, right);
        if (!b) return;
        if (builtin == KN_BUILTIN_IO_STRING_EQUALS)
            sema_lower_info_bool_const(e, kn_strcmp(a, b) == 0);
        else
        {
            size_t m = kn_strlen(b);
            if (m > 2147483647u - (unsigned)n) return;
            char *out = kn_malloc((size_t)n + m + 1);
            kn_memcpy(out, a, n);
            kn_memcpy(out + n, b, m + 1);
            sema_lower_info_string_const(e, out);
        }
    }
    kn_memset(&e->resolved_call, 0, sizeof(e->resolved_call));
    kn_memset(&e->resolved_binary, 0, sizeof(e->resolved_binary));
}

static Type sema_expr(Sema *s, Expr *e)
{
    Type unknown = type_make(TY_UNKNOWN);
    if (!e) return unknown;
    if (!sema_enter_expr(s, e))
    {
        e->type = unknown;
        return unknown;
    }
    if (e->coalesce)
    {
        Type result = e->kind == EXPR_IF ? e->type : sema_coalesce(s, e);
        sema_leave_expr(s);
        return result;
    }
    Expr *guard = !e->null_safe ? NULL :
        e->kind == EXPR_MEMBER_CALL ? e->v.member_call.recv :
        e->kind == EXPR_MEMBER ? e->v.member.recv : NULL;
    int fallback = e->null_safe == 2;
    e->null_safe = 0;
    int expanded = e->is_expansion;
    Type result = sema_expr_impl(s, e);
    if (e->foreach_length && result.kind != TY_INT && result.kind != TY_UNKNOWN)
        sema_error(s, e->line, e->col, 1, "Invalid Foreach", "Length() must return int");
    e->is_expansion = expanded;
    // A successful variadic bind has moved every expansion inside its pack.
    // Reject unconsumed markers, including builtin and dynamic invocations.
    ExprList *remaining = e->kind == EXPR_CALL ? &e->v.call.args :
        e->kind == EXPR_MEMBER_CALL ? &e->v.member_call.args :
        e->kind == EXPR_INVOKE ? &e->v.invoke.args :
        e->kind == EXPR_NEW ? &e->v.new_expr.args : NULL;
    for (int i = 0; remaining && i < remaining->count; ++i)
    {
        Expr *item = remaining->items[i];
        if (item && item->is_expansion)
        {
            sema_error(s, item->line, item->col, 1, "Invalid Expand",
                       "Expand is only valid in the variadic tail of a call");
            break;
        }
    }
    // Only a literal or direct reference can still acquire a typed entry point.
    // A previously materialized dynamic wrapper has no typed slot.
    if (result.callable > 1 && e->kind != EXPR_ANON_FUNC && e->kind != EXPR_FUNC_REF)
    {
        int nullable = result.nullable;
        result = type_class("IO.Type.Object.Function");
        result.nullable = nullable;
        e->type = result;
    }
    if (guard && result.kind != TY_UNKNOWN)
    {
        Expr *missing = NULL;
        if (!is_nullable_reference(guard->type))
            sema_error(s, e->line, e->col, 1, "Invalid Null Access", "Null-safe access requires a reference");
        if (is_nullable_reference(result))
        {
            result.nullable = 1;
            missing = new_expr(EXPR_NULL, e->line, e->col);
            missing->type = type_make(TY_NULL);
        }
        else if (!fallback && result.kind != TY_VOID)
            sema_error(s, e->line, e->col, 1, "Invalid Null Access", "Use ?? to supply a scalar fallback");
        Expr *access = (Expr *)kn_malloc(sizeof(Expr));
        *access = *e;
        null_guard(e, guard, access, missing, result);
    }
    if (!result.callable && result.kind == TY_CLASS)
    {
        if (e->kind == EXPR_FUNC_REF && e->v.func_ref.qname)
        {
            Func *fn = functable_find(&s->funcs, e->v.func_ref.qname);
            if (fn) result = e->type = function_signature(fn->ret_type, fn->params.items, fn->params.count,
                fn->safety == SAFETY_UNSAFE || fn->is_delegate || fn->is_async || fn->is_variadic ||
                (fn->is_extern && fn->safety != SAFETY_TRUSTED));
        }
        else if (e->kind == EXPR_ANON_FUNC)
            result = e->type = function_signature(e->v.anon_func.ret_type, e->v.anon_func.params,
                e->v.anon_func.param_count, e->v.anon_func.safety == SAFETY_UNSAFE);
    }
    if (!guard && result.kind != TY_UNKNOWN && !kn_diag_error_count())
    {
        ExprKind before = e->kind;
        fold_text(s, e);
        if (before != e->kind) result = e->type;
    }
    if (is_async_task_type(result) && result.sub)
        e->async_result_type = *result.sub;
    sema_leave_expr(s);
    return result;
}

static int sema_binary_integer_bits(const Sema *s, Type type)
{
    if (type.kind == TY_ISIZE || type.kind == TY_USIZE)
        return s && s->target_pointer_bits == 32 ? 32 : 64;
    return int_bits(type.kind);
}

static Type sema_binary_normalize_integer_coercion(const Sema *s, Type type)
{
    if (type.kind == TY_ISIZE)
        return type_make(sema_binary_integer_bits(s, type) == 32 ? TY_I32 : TY_I64);
    if (type.kind == TY_USIZE)
        return type_make(sema_binary_integer_bits(s, type) == 32 ? TY_U32 : TY_U64);
    return type;
}

static Type sema_binary_set_plan(Expr *e, KnBinaryLoweringKind kind, Type result,
                                 Type lhs_coercion, Type rhs_coercion,
                                 KnBinaryPointerSide pointer_side, bool is_unsigned,
                                 int integer_bits)
{
    e->resolved_binary.kind = kind;
    e->resolved_binary.lhs_coercion = lhs_coercion;
    e->resolved_binary.rhs_coercion = rhs_coercion;
    e->resolved_binary.pointer_side = pointer_side;
    e->resolved_binary.is_unsigned = is_unsigned ? 1 : 0;
    e->resolved_binary.integer_bits = integer_bits;
    e->type = result;
    return e->type;
}

static Type sema_binary_numeric_coercion(Sema *s, Type lhs, Type rhs)
{
    if (is_float_kind(lhs.kind) || is_float_kind(rhs.kind))
    {
        if (is_float_kind(lhs.kind) && is_float_kind(rhs.kind))
            return float_bits(lhs.kind) >= float_bits(rhs.kind) ? lhs : rhs;
        return is_float_kind(lhs.kind) ? lhs : rhs;
    }

    int lhs_bits = sema_binary_integer_bits(s, lhs);
    int rhs_bits = sema_binary_integer_bits(s, rhs);
    int bits = lhs_bits > rhs_bits ? lhs_bits : rhs_bits;
    bool is_unsigned = is_unsigned_kind(lhs.kind) || is_unsigned_kind(rhs.kind);
    if (bits <= 8) return type_make(is_unsigned ? TY_U8 : TY_I8);
    if (bits <= 16) return type_make(is_unsigned ? TY_U16 : TY_I16);
    if (bits <= 32) return type_make(is_unsigned ? TY_U32 : TY_I32);
    return type_make(is_unsigned ? TY_U64 : TY_I64);
}

static Type sema_binary_expr(Sema *s, Expr *e)
{
    Type unknown = type_make(TY_UNKNOWN);
    e->resolved_binary.kind = KN_BINARY_LOWER_UNRESOLVED;
    e->resolved_binary.lhs_coercion = unknown;
    e->resolved_binary.rhs_coercion = unknown;
    e->resolved_binary.pointer_side = KN_BINARY_POINTER_NONE;
    e->resolved_binary.is_unsigned = 0;
    e->resolved_binary.integer_bits = 0;

    Type lt = sema_expr(s, e->v.binary.left);
    Type rt = sema_expr(s, e->v.binary.right);
    TokenType op = (TokenType)e->v.binary.op;
    if (lt.kind == TY_UNKNOWN || rt.kind == TY_UNKNOWN)
        return sema_binary_set_plan(e, KN_BINARY_LOWER_UNRESOLVED, unknown, unknown, unknown,
                                    KN_BINARY_POINTER_NONE, false, 0);

    if (op == TOK_PLUS || op == TOK_MINUS)
    {
        if (lt.kind == TY_PTR && is_integer_kind(rt.kind))
        {
            check_ptr_safety(s, e->line, e->col, 1, "Safe function cannot use pointer arithmetic");
            return sema_binary_set_plan(e, KN_BINARY_LOWER_POINTER_ARITHMETIC, lt,
                                        lt, type_make(TY_I64), KN_BINARY_POINTER_LHS, false, 0);
        }
        if (op == TOK_PLUS && rt.kind == TY_PTR && is_integer_kind(lt.kind))
        {
            check_ptr_safety(s, e->line, e->col, 1, "Safe function cannot use pointer arithmetic");
            return sema_binary_set_plan(e, KN_BINARY_LOWER_POINTER_ARITHMETIC, rt,
                                        type_make(TY_I64), rt, KN_BINARY_POINTER_RHS, false, 0);
        }
    }
    if (op == TOK_PLUS || op == TOK_MINUS || op == TOK_STAR || op == TOK_SLASH || op == TOK_PERCENT)
    {
        bool lhs_cstr = (lt.kind == TY_PTR && lt.elem == TY_CHAR && lt.ptr_depth == 1);
        bool rhs_cstr = (rt.kind == TY_PTR && rt.elem == TY_CHAR && rt.ptr_depth == 1);
        bool lhs_concat_text = (lt.kind == TY_STRING) || lhs_cstr;
        bool rhs_concat_text = (rt.kind == TY_STRING) || rhs_cstr;
        bool lhs_stringify = lt.kind != TY_UNKNOWN && lt.kind != TY_VOID;
        bool rhs_stringify = rt.kind != TY_UNKNOWN && rt.kind != TY_VOID;
        if (op == TOK_PLUS &&
            ((lhs_concat_text && rhs_stringify) || (rhs_concat_text && lhs_stringify)) &&
            !(lhs_cstr && rhs_cstr))
        {
            Type string_type = type_make(TY_STRING);
            return sema_binary_set_plan(e, KN_BINARY_LOWER_STRING_CONCAT, string_type,
                                        string_type, string_type, KN_BINARY_POINTER_NONE, false, 0);
        }
        if (!is_numeric_kind(lt.kind) || !is_numeric_kind(rt.kind))
            sema_error(s, e->line, e->col, 1, "Type Mismatch", "Arithmetic operators require numeric types");

        Type result;
        if (lt.kind == rt.kind)
            result = lt;
        else if (is_float_kind(lt.kind) || is_float_kind(rt.kind))
            result = sema_binary_numeric_coercion(s, lt, rt);
        else
            result = lt; // existing mixed-integer rule casts to the left operand type
        Type coercion = sema_binary_normalize_integer_coercion(s, result);
        return sema_binary_set_plan(e, KN_BINARY_LOWER_NUMERIC_ARITHMETIC, result,
                                    coercion, coercion, KN_BINARY_POINTER_NONE,
                                    is_unsigned_kind(coercion.kind),
                                    sema_binary_integer_bits(s, coercion));
    }
    if (op == TOK_AMP || op == TOK_BITOR || op == TOK_XOR || op == TOK_SHL || op == TOK_SHR)
    {
        if (!is_integer_kind(lt.kind) || !is_integer_kind(rt.kind))
            sema_error(s, e->line, e->col, 1, "Type Mismatch", "Bitwise operators require integer types");
        int lb = sema_binary_integer_bits(s, lt);
        int rb = sema_binary_integer_bits(s, rt);
        int bits = lb > rb ? lb : rb;
        bool is_unsigned = is_unsigned_kind(lt.kind) || is_unsigned_kind(rt.kind);
        TypeKind result_kind;
        if (bits <= 8) result_kind = is_unsigned ? TY_U8 : TY_I8;
        else if (bits <= 16) result_kind = is_unsigned ? TY_U16 : TY_I16;
        else if (bits <= 32) result_kind = is_unsigned ? TY_U32 : TY_I32;
        else result_kind = is_unsigned ? TY_U64 : TY_INT;
        Type result = type_make(result_kind);
        return sema_binary_set_plan(e, KN_BINARY_LOWER_BITWISE, result,
                                    result, result, KN_BINARY_POINTER_NONE, is_unsigned,
                                    sema_binary_integer_bits(s, result));
    }
    if (op == TOK_EQ || op == TOK_NE)
    {
        Type bool_type = type_make(TY_BOOL);
        Type erased_reference = type_ptr(TY_BYTE);
        // A nullable view has the same identity comparison as its base.
        lt.nullable = rt.nullable = 0;
        if ((lt.kind == TY_NULL && (rt.kind == TY_PTR || rt.kind == TY_CLASS || rt.kind == TY_STRING || rt.kind == TY_NULL)) ||
            (rt.kind == TY_NULL && (lt.kind == TY_PTR || lt.kind == TY_CLASS || lt.kind == TY_STRING || lt.kind == TY_NULL)))
            return sema_binary_set_plan(e, KN_BINARY_LOWER_REFERENCE_EQUALITY, bool_type,
                                        erased_reference, erased_reference, KN_BINARY_POINTER_NONE, false, 0);

        if (lt.kind == TY_STRING && rt.kind == TY_STRING)
            return sema_binary_set_plan(e, KN_BINARY_LOWER_STRING_EQUALITY, bool_type,
                                        lt, rt, KN_BINARY_POINTER_NONE, false, 0);

        if (lt.kind == TY_PTR && rt.kind == TY_PTR && type_equal(lt, rt))
            return sema_binary_set_plan(e, KN_BINARY_LOWER_REFERENCE_EQUALITY, bool_type,
                                        erased_reference, erased_reference, KN_BINARY_POINTER_NONE, false, 0);

        if (!(type_equal(lt, rt) || (is_numeric_kind(lt.kind) && is_numeric_kind(rt.kind))))
        {
            sema_error(s, e->line, e->col, 1, "Type Mismatch", type_mismatch_detail(lt, rt));
            return sema_binary_set_plan(e, KN_BINARY_LOWER_UNRESOLVED, unknown,
                                        unknown, unknown, KN_BINARY_POINTER_NONE, false, 0);
        }

        if (is_numeric_kind(lt.kind) && is_numeric_kind(rt.kind))
        {
            Type coercion = sema_binary_numeric_coercion(s, lt, rt);
            return sema_binary_set_plan(e, KN_BINARY_LOWER_NUMERIC_COMPARISON, bool_type,
                                        coercion, coercion, KN_BINARY_POINTER_NONE,
                                        is_unsigned_kind(coercion.kind),
                                        sema_binary_integer_bits(s, coercion));
        }
        if (lt.kind == TY_CLASS && rt.kind == TY_CLASS)
            return sema_binary_set_plan(e, KN_BINARY_LOWER_REFERENCE_EQUALITY, bool_type,
                                        erased_reference, erased_reference, KN_BINARY_POINTER_NONE, false, 0);

        if ((lt.kind == TY_BOOL && rt.kind == TY_BOOL) ||
            (lt.kind == TY_ENUM && rt.kind == TY_ENUM && type_equal(lt, rt)))
            return sema_binary_set_plan(e, KN_BINARY_LOWER_SCALAR_EQUALITY, bool_type,
                                        lt, rt, KN_BINARY_POINTER_NONE, false, 0);

        sema_error(s, e->line, e->col, 1, "Type Mismatch",
                   "Equality is not defined for aggregate or any values");
        return sema_binary_set_plan(e, KN_BINARY_LOWER_UNRESOLVED, unknown,
                                    unknown, unknown,
                                    KN_BINARY_POINTER_NONE, false, 0);
    }
    if (op == TOK_LT || op == TOK_LE || op == TOK_GT || op == TOK_GE)
    {
        if (!is_numeric_kind(lt.kind) || !is_numeric_kind(rt.kind))
            sema_error(s, e->line, e->col, 1, "Type Mismatch", "Comparison requires numeric types");
        Type coercion = sema_binary_numeric_coercion(s, lt, rt);
        return sema_binary_set_plan(e, KN_BINARY_LOWER_NUMERIC_COMPARISON, type_make(TY_BOOL),
                                    coercion, coercion, KN_BINARY_POINTER_NONE,
                                    is_unsigned_kind(coercion.kind),
                                    sema_binary_integer_bits(s, coercion));
    }
    if (op == TOK_ANDAND || op == TOK_OROR)
    {
        if (lt.kind != TY_BOOL || rt.kind != TY_BOOL)
            sema_error(s, e->line, e->col, 1, "Type Mismatch", "Logical operators require bool");
        Type bool_type = type_make(TY_BOOL);
        return sema_binary_set_plan(e, KN_BINARY_LOWER_LOGICAL_SHORT_CIRCUIT, bool_type,
                                    bool_type, bool_type, KN_BINARY_POINTER_NONE, false, 0);
    }
    sema_error(s, e->line, e->col, 1, "Invalid Operator", "Unknown binary operator");
    return sema_binary_set_plan(e, KN_BINARY_LOWER_UNRESOLVED, unknown, unknown, unknown,
                                KN_BINARY_POINTER_NONE, false, 0);
}

static Type sema_if_expr(Sema *s, Expr *e)
{
    Type ct = sema_expr(s, e->v.if_expr.cond);
    if (!(ct.kind == TY_BOOL || is_integer_kind(ct.kind)))
        sema_error(s, e->line, e->col, 1, "Type Mismatch", "If expression condition must be bool or integer");
    Type tt = sema_expr(s, e->v.if_expr.then_expr);
    Type et = sema_expr(s, e->v.if_expr.else_expr);
    e->type = merge_branch_types(s, e->line, e->col,
                                 e->v.if_expr.then_expr, tt,
                                 e->v.if_expr.else_expr, et,
                                 "Expression branches must have compatible types");
    return e->type;
}

static Type sema_switch_expr(Sema *s, Expr *e)
{
    Type vt = sema_expr(s, e->v.switch_expr.value);
    Type result = type_make(TY_UNKNOWN);
    int default_count = 0;
    for (int i = 0; i < e->v.switch_expr.cases.count; i++)
    {
        ExprSwitchCase *c = &e->v.switch_expr.cases.items[i];
        if (c->is_default)
        {
            default_count++;
        }
        else
        {
            Type mt = sema_expr(s, c->match);
            if (!types_support_switch_match(vt, mt))
                sema_error(s, c->match->line, c->match->col, 1, "Type Mismatch",
                           "Switch case value is not comparable to Switch value");
        }

        Type bt = sema_expr(s, c->body);
        if (result.kind == TY_UNKNOWN)
            result = bt;
        else
            result = merge_branch_types(s, e->line, e->col, c->body, bt, 0, result,
                                        "Switch expression cases must have compatible types");
    }
    if (default_count == 0)
        sema_error(s, e->line, e->col, 1, "Missing Default Case", "Switch expression requires Case(default)");
    if (default_count > 1)
        sema_error(s, e->line, e->col, 1, "Duplicate Default Case", "Switch expression can only have one Case(default)");
    if (result.kind == TY_UNKNOWN)
        sema_error(s, e->line, e->col, 1, "Default Literal", "Switch expression requires at least one typed case body");
    if (result.kind != TY_UNKNOWN)
    {
        for (int i = 0; i < e->v.switch_expr.cases.count; i++)
            bind_default_literal_type(s, e->v.switch_expr.cases.items[i].body, result,
                                      "Default literal requires Switch expression result type");
    }
    e->type = result;
    return e->type;
}

static Type sema_is_expr(Sema *s, Expr *e)
{
    Type value_type = sema_expr(s, e->v.is_expr.expr);
    Type target = e->v.is_expr.target;
    validate_type_ref(s, &target, e->line, e->col, 0);
    e->v.is_expr.target = target;
    if (target.kind == TY_VOID)
        sema_error(s, e->line, e->col, 1, "Invalid Is", "Is target type cannot be void");
    if (value_type.kind == TY_ANY && !any_is_supported_target(target))
        sema_error(s, e->line, e->col, 1, "Invalid Is",
                   "any only supports Is with primitive, enum, string, object, or any targets");
    e->type = type_make(TY_BOOL);
    return e->type;
}

static bool bind_property_update(Sema *s, Expr *e, Type value_type)
{
    static const char getter_prefix[] = "__propget$";
    Expr *getter = e->v.unary.expr;
    if (!getter || getter->kind != EXPR_MEMBER_CALL || !getter->v.member_call.method_owner ||
        kn_strncmp(getter->v.member_call.name, getter_prefix, sizeof(getter_prefix) - 1) != 0)
        return false;

    const char *name = getter->v.member_call.name + sizeof(getter_prefix) - 1;
    Expr *receiver = getter->v.member_call.recv;
    ClassDecl *owner = NULL;
    int index = -1;
    bool is_static = getter->v.member_call.is_static != 0;
    Method *setter = is_static
        ? find_property_setter_hierarchy(s, find_class(s, getter->v.member_call.static_type),
                                         name, 1, &owner, &index)
        : find_instance_accessor(s, receiver->type.name, name, true, &owner, &index);
    if (!setter)
    {
        sema_error(s, e->line, e->col, 1, "Invalid Assignment", "Property has no setter");
        return true;
    }
    if (!type_equal(value_type, setter->params.items[0].type))
    {
        sema_error(s, e->line, e->col, 1, "Type Mismatch", "Property getter and setter have different value types");
        return true;
    }
    if (owner) check_access(s, owner, setter->access, e->line, e->col);
    check_call_safety(s, setter->safety, e->line, e->col, 1);
    // Both calls use this receiver. The setter takes the updated value computed
    // by the unary operator, so its argument must not evaluate the getter again.
    Expr *call = e->v.unary.property_setter;
    if (!call)
    {
        call = new_expr(EXPR_MEMBER_CALL, e->line, e->col);
        rewrite_expr_to_property_call(call, receiver, setter->name, getter);
        e->v.unary.property_setter = call;
    }
    call->type = setter->ret_type;
    call->v.member_call.is_static = is_static;
    call->v.member_call.static_type = getter->v.member_call.static_type;
    call->v.member_call.method_index = index;
    call->v.member_call.method_owner = owner ? class_qname(owner) : getter->v.member_call.method_owner;
    return true;
}

static Type sema_unary_expr(Sema *s, Expr *e)
{
    Expr *operand = e->v.unary.expr;
    if (operand && (e->v.unary.op == TOK_AMP || e->v.unary.op == TOK_PLUSPLUS || e->v.unary.op == TOK_MINUSMINUS))
    {
        operand->addressed = 1;
    }
    Type vt = sema_expr(s, operand);
    if (e->v.unary.op == TOK_PLUSPLUS || e->v.unary.op == TOK_MINUSMINUS)
    {
        if (operand && operand->kind == EXPR_INDEX && operand->v.index.recv->type.kind == TY_STRING)
            sema_error(s, e->line, e->col, 1, "Invalid Assignment",
                       "String bytes are read-only. Use ToChars() for a writable array");
        if (!bind_property_update(s, e, vt) && !is_lvalue_expr(e->v.unary.expr))
            sema_error(s, e->line, e->col, 1, "Invalid Assignment", "Increment/decrement target must be assignable");
        if (e->v.unary.expr->kind == EXPR_VAR)
        {
            VarSym *v = scope_find(s->scope, e->v.unary.expr->v.var.name);
            if (v && v->is_const)
                sema_error(s, e->line, e->col, 1, "Const Assignment", "Cannot modify const variable");
        }
        if (e->v.unary.expr->kind == EXPR_MEMBER && e->v.unary.expr->v.member.is_enum_const)
            sema_error(s, e->line, e->col, 1, "Invalid Assignment", "Cannot modify enum constant");
        if (!(is_numeric_kind(vt.kind) || vt.kind == TY_PTR))
            sema_error(s, e->line, e->col, 1, "Type Mismatch", "Increment/decrement requires numeric or pointer type");
        if (vt.kind == TY_PTR)
            check_ptr_safety(s, e->line, e->col, 1, "Safe function cannot modify pointer with increment/decrement");
        e->type = vt;
        return e->type;
    }
    if (e->v.unary.op == TOK_MINUS)
    {
        if (!is_numeric_kind(vt.kind))
            sema_error(s, e->line, e->col, 1, "Type Mismatch", "Unary '-' requires numeric type");
        e->type = vt;
        return e->type;
    }
    if (e->v.unary.op == TOK_NOT)
    {
        if (vt.kind != TY_BOOL)
            sema_error(s, e->line, e->col, 1, "Type Mismatch", "Unary '!' requires bool");
        e->type = type_make(TY_BOOL);
        return e->type;
    }
    if (e->v.unary.op == TOK_TILDE)
    {
        if (!is_integer_kind(vt.kind))
            sema_error(s, e->line, e->col, 1, "Type Mismatch", "Unary '~' requires integer type");
        e->type = vt;
        return e->type;
    }
    if (e->v.unary.op == TOK_STAR)
    {
        if (vt.kind != TY_PTR)
            sema_error(s, e->line, e->col, 1, "Type Mismatch", "Unary '*' requires pointer type");
        check_ptr_safety(s, e->line, e->col, 1, "Safe function cannot dereference pointer");
        Type elem;
        if (vt.ptr_depth > 1)
        {
            elem = type_ptr(vt.elem);
            elem.ptr_depth = vt.ptr_depth - 1;
            elem.name = vt.name;
        }
        else
        {
            elem = type_make(vt.elem);
            elem.name = vt.name;
        }
        e->type = elem;
        return e->type;
    }
    if (e->v.unary.op == TOK_AMP)
    {
        if (e->v.unary.expr && e->v.unary.expr->kind == EXPR_FUNC_REF)
        {
            Type ptr = type_ptr(TY_BYTE);
            ptr.ptr_depth = 1;
            e->type = ptr;
            return e->type;
        }
        if (!is_lvalue_expr(e->v.unary.expr))
            sema_error(s, e->line, e->col, 1, "Invalid Address", "Address-of requires an assignable expression");
        if (vt.kind == TY_ARRAY)
            sema_error(s, e->line, e->col, 1, "Invalid Address", "Address-of array not supported");
        Type ptr;
        if (vt.kind == TY_PTR)
        {
            ptr = type_ptr(vt.elem);
            ptr.ptr_depth = vt.ptr_depth + 1;
            ptr.name = vt.name;
        }
        else
        {
            ptr = type_ptr(vt.kind);
            ptr.name = vt.name;
        }
        e->type = ptr;
        return e->type;
    }
    sema_error(s, e->line, e->col, 1, "Invalid Operator", "Unknown unary operator");
    return type_make(TY_UNKNOWN);
}

static Type sema_index_expr(Sema *s, Expr *e, Expr *assignment)
{
    if (e->v.index.recv && e->v.index.recv->kind == EXPR_VAR)
        e->v.index.recv->borrow_bytes = !assignment && !e->addressed;
    Type rt = sema_expr(s, e->v.index.recv);
    if (rt.kind == TY_CLASS)
    {
        Expr *call = assignment ? assignment : e;
        Expr *recv = e->v.index.recv;
        Expr *index = e->v.index.index;
        Expr *value = assignment ? assignment->v.assign.value : NULL;
        const char *method = assignment ? "Store" : e->v.index.foreach_item ? "ItemAt" : "Fetch";
        if (assignment && assignment->v.assign.is_compound)
        {
            sema_error(s, e->line, e->col, 1, "Invalid Update", "Collection indexing supports reads and simple assignment");
            return type_make(TY_UNKNOWN);
        }
        rewrite_expr_to_property_call(call, recv, method, index);
        call->v.member_call.bound_index_receiver = 1;
        if (value) exprlist_push(&call->v.member_call.args, value);
        return sema_expr_impl(s, call);
    }
    Type it = sema_expr(s, e->v.index.index);
    if (!is_integer_kind(it.kind))
        sema_error(s, e->line, e->col, 1, "Type Mismatch", "Index requires integer type");
    if (rt.kind == TY_PACKAGE)
    {
        int64_t idx = 0;
        if (!eval_const_expr_scoped(s, e->v.index.index, &idx))
        {
            sema_error(s, e->line, e->col, 1, "Invalid Package Index", "Package index must be a compile-time constant");
            e->type = type_make(TY_UNKNOWN);
            return e->type;
        }
        if (idx < 0 || idx >= rt.package_count)
        {
            sema_error(s, e->line, e->col, 1, "Invalid Package Index", "Package index out of range");
            e->type = type_make(TY_UNKNOWN);
            return e->type;
        }
        e->v.index.package_index = (int)idx;
        e->type = rt.package_elems[(int)idx];
        return e->type;
    }
    if (rt.kind == TY_ARRAY)
    {
        Type elem = type_immediate_elem(rt);
        e->type = elem;
        return e->type;
    }
    if (rt.kind == TY_STRING)
    {
        if (assignment)
            sema_error(s, e->line, e->col, 1, "Invalid Assignment",
                       "String bytes are read-only. Use ToChars() for a writable array");
        e->type = type_make(TY_CHAR);
        return e->type;
    }
    if (rt.kind == TY_PTR)
    {
        check_ptr_safety(s, e->line, e->col, 1, "Safe function cannot index pointer");
        Type elem;
        if (rt.ptr_depth > 1)
        {
            elem = type_ptr(rt.elem);
            elem.ptr_depth = rt.ptr_depth - 1;
            elem.name = rt.name;
        }
        else
        {
            elem = type_make(rt.elem);
            elem.name = rt.name;
        }
        e->type = elem;
        return e->type;
    }
    sema_error(s, e->line, e->col, 1, "Invalid Index", "Indexing requires array, string or pointer");
    return type_make(TY_UNKNOWN);
}

static Type sema_cast_expr(Sema *s, Expr *e)
{
    Type cast_type = e->v.cast.type;
    Type value_type = sema_expr(s, e->v.cast.expr);
    e->v.cast.custom_method_index = -1;
    e->v.cast.custom_method_owner = 0;
    validate_type_ref(s, &cast_type, e->line, e->col, 1);
    e->v.cast.type = cast_type;
    if (cast_type.callable)
    {
        if (!type_assignable(s, cast_type, value_type))
            sema_error(s, e->line, e->col, 1, "Invalid Cast", "A typed function requires a matching safe signature");
        else check_implicit_conversion(s, cast_type, e->v.cast.expr);
        return e->type = cast_type;
    }
    // Validate that cast_type is a valid type
    if (cast_type.kind == TY_UNKNOWN)
        sema_error(s, e->line, e->col, 1, "Unknown Type", "Cast target type is unknown");

    if (cast_type.kind == TY_ARRAY && value_type.kind == TY_PACKAGE)
    {
        Type elem = type_immediate_elem(cast_type);
        for (int i = 0; i < value_type.package_count; i++)
        {
            if (!type_assignable(s, elem, value_type.package_elems[i]))
                sema_error(s, e->line, e->col, 1, "Invalid Cast", type_mismatch_detail(elem, value_type.package_elems[i]));
        }
        e->type = cast_type;
        return e->type;
    }

    // Special case: allow [Object.Function](void*) — wraps a raw pointer as a callable object.
    if (cast_type.kind == TY_CLASS && is_function_object_type(s, cast_type) && value_type.kind == TY_PTR)
    {
        check_ptr_safety(s, e->line, e->col, 1, "Safe function cannot cast pointer to Object.Function");
        e->type = cast_type;
        return e->type;
    }

    // Official runtime packages occasionally exchange an opaque collection
    // handle with C.  Keep that reinterpretation explicit and restricted to
    // Trusted/Unsafe code instead of exposing collection layouts in FFI v1.
    bool cast_collection = cast_type.kind == TY_CLASS && cast_type.name &&
        (kn_strcmp(cast_type.name, "IO.Collection.list") == 0 ||
         kn_strcmp(cast_type.name, "IO.Collection.dict") == 0 ||
         kn_strcmp(cast_type.name, "IO.Collection.set") == 0);
    bool value_collection = value_type.kind == TY_CLASS && value_type.name &&
        (kn_strcmp(value_type.name, "IO.Collection.list") == 0 ||
         kn_strcmp(value_type.name, "IO.Collection.dict") == 0 ||
         kn_strcmp(value_type.name, "IO.Collection.set") == 0);
    if ((cast_collection && value_type.kind == TY_PTR) ||
        (cast_type.kind == TY_PTR && value_collection))
    {
        check_ptr_safety(s, e->line, e->col, 1,
                         "Safe function cannot reinterpret an opaque collection handle");
        e->type = cast_type;
        return e->type;
    }

    // Dynamic collections expose elements as `any`. An explicit cast back to
    // an object reference is the typed boundary for callers; codegen performs
    // the same runtime hierarchy check used by ordinary object casts.
    if (cast_type.kind == TY_CLASS && value_type.kind == TY_ANY)
    {
        e->type = cast_type;
        return e->type;
    }

    if (cast_type.kind == TY_CLASS && (value_type.kind == TY_CLASS || value_type.kind == TY_NULL))
    {
        if (explicit_object_cast_allowed(s, cast_type, value_type))
        {
            e->type = cast_type;
            return e->type;
        }
    }

    if (cast_type.kind == TY_CLASS)
    {
        const char *cast_owner = 0;
        int cast_index = -1;
        int cast_ambiguous = 0;
        Method *cast_method = find_custom_cast_method_for_source(s, cast_type, value_type,
                                                                 &cast_owner, &cast_index,
                                                                 &cast_ambiguous);
        if (cast_ambiguous)
            sema_error(s, e->line, e->col, 1, "Ambiguous Cast", "Multiple custom cast methods match this value");
        if (cast_method)
        {
            Type arg_type = cast_method->params.items[0].type;
            if (!type_assignable(s, arg_type, value_type))
                sema_error(s, e->line, e->col, 1, "Invalid Cast", type_mismatch_detail(arg_type, value_type));
            e->v.cast.custom_method_owner = cast_owner;
            e->v.cast.custom_method_index = cast_index;
            e->type = cast_type;
            return e->type;
        }
    }

    if (cast_type.kind == TY_CLASS && (value_type.kind == TY_CLASS || value_type.kind == TY_NULL))
        sema_error(s, e->line, e->col, 1, "Invalid Cast", invalid_cast_detail(value_type, cast_type));

    // Disallow casting to object/schema types outside checked object-reference casts.
    if (cast_type.kind == TY_CLASS || cast_type.kind == TY_STRUCT)
        sema_error(s, e->line, e->col, 1, "Invalid Cast", "Cannot cast to Object types; use Object conversions instead");

    // Object source values are also disallowed for non-object explicit casts.
    if (value_type.kind == TY_CLASS || value_type.kind == TY_STRUCT)
        sema_error(s, e->line, e->col, 1, "Invalid Cast", "Cannot cast Object values; use Object conversions instead");

    // Explicit cast supports all non-object types.
    // Keep safety checks for raw pointer/integer reinterprets.
    if (cast_type.kind == TY_PTR && is_integer_kind(value_type.kind))
        check_int_to_ptr_safety(s, cast_type, value_type, e->v.cast.expr);
    if (is_integer_kind(cast_type.kind) && value_type.kind == TY_PTR)
        check_ptr_safety(s, e->line, e->col, 1, "Safe function cannot cast pointer to integer");

    e->type = cast_type;
    return e->type;
}

static Type sema_anon_func_expr(Sema *s, Expr *e)
{
    validate_type_ref(s, &e->v.anon_func.ret_type, e->line, e->col, 1);
    {
        ParamList params;
        params.items = e->v.anon_func.params;
        params.count = e->v.anon_func.param_count;
        params.cap = e->v.anon_func.param_cap;
        validate_param_defaults(s, &params, e->line, e->col, 0);
    }

    Func fake;
    kn_memset(&fake, 0, sizeof(fake));
    fake.ret_type = e->v.anon_func.ret_type;
    fake.safety = e->v.anon_func.safety;

    Func *prev_cur = s->current;
    Method *prev_method = s->current_method;
    Scope *prev_scope = s->scope;
    const char *prev_unit = s->current_unit;
    ClassDecl *prev_class = s->current_class;
    int prev_static = s->current_is_static;
    int prev_in_block = s->in_block_literal;
    BlockRecordList *prev_records = s->block_records;
    Safety prev_block_safety = s->block_safety;

    s->current = &fake;
    s->current_method = 0;
    s->current_unit = prev_unit;
    s->current_class = prev_class;
    s->current_is_static = prev_static;
    s->in_block_literal = 0;
    s->block_records = 0;
    s->block_safety = SAFETY_SAFE;

    Scope sc;
    sc.vars = 0;
    sc.parent = prev_scope;
    s->scope = &sc;
    for (int i = 0; i < e->v.anon_func.param_count; i++)
    {
        Param *pr = &e->v.anon_func.params[i];
        scope_add_param(s, &sc, pr->name, pr->type, e->line, e->col);
    }
    sema_stmt(s, e->v.anon_func.body);

    s->scope = prev_scope;
    s->current = prev_cur;
    s->current_method = prev_method;
    s->current_unit = prev_unit;
    s->current_class = prev_class;
    s->current_is_static = prev_static;
    s->in_block_literal = prev_in_block;
    s->block_records = prev_records;
    s->block_safety = prev_block_safety;

    e->type = type_class("IO.Type.Object.Function");
    return e->type;
}

static Type sema_block_literal_expr(Sema *s, Expr *e)
{
    if (sema_is_freestanding_core())
        sema_error(s, e->line, e->col, 1, "Freestanding Core", "Block literals require freestanding gc runtime");
    if (e->v.block_lit.safety != SAFETY_UNSAFE)
    {
        for (int i = 0; i < e->v.block_lit.records.count; i++)
        {
            if (e->v.block_lit.records.items[i].nested_depth > 0)
                sema_error(s, e->line, e->col, 1, "Unsafe Block", "Record inside nested control flow requires Unsafe Block");
        }
    }

    Func fake;
    kn_memset(&fake, 0, sizeof(fake));
    fake.ret_type = type_make(TY_VOID);
    fake.safety = e->v.block_lit.safety;

    Func *prev_cur = s->current;
    Method *prev_method = s->current_method;
    Scope *prev_scope = s->scope;
    const char *prev_unit = s->current_unit;
    ClassDecl *prev_class = s->current_class;
    int prev_static = s->current_is_static;
    int prev_in_block = s->in_block_literal;
    BlockRecordList *prev_records = s->block_records;
    Safety prev_block_safety = s->block_safety;

    s->current = &fake;
    s->current_method = 0;
    s->current_unit = prev_unit;
    s->current_class = prev_class;
    s->current_is_static = prev_static;
    s->in_block_literal = 1;
    s->block_records = &e->v.block_lit.records;
    s->block_safety = e->v.block_lit.safety;

    Scope sc;
    sc.vars = 0;
    sc.parent = prev_scope;
    s->scope = &sc;
    sema_stmt(s, e->v.block_lit.body);

    s->scope = prev_scope;
    s->current = prev_cur;
    s->current_method = prev_method;
    s->current_unit = prev_unit;
    s->current_class = prev_class;
    s->current_is_static = prev_static;
    s->in_block_literal = prev_in_block;
    s->block_records = prev_records;
    s->block_safety = prev_block_safety;

    e->type = type_class("IO.Type.Object.Block");
    return e->type;
}

static Type sema_typed_invoke(Sema *s, Expr *e, Type ct)
{
    if (call_has_named_args(&e->v.invoke.arg_names))
        sema_error(s, e->line, e->col, 1, "Invalid Named Argument", "Function values have no parameter names");
    if (e->v.invoke.args.count != ct.package_count)
        sema_error(s, e->line, e->col, 1, "Invalid Call", "Argument count differs from function signature");
    for (int i = 0; i < e->v.invoke.args.count && i < ct.package_count; ++i)
    {
        Expr *arg = e->v.invoke.args.items[i];
        Type expected = ct.package_elems[i];
        if (arg->kind == EXPR_DEFAULT && !arg->typed_default) arg->type = expected;
        if (!type_assignable(s, expected, arg->type))
            sema_error(s, arg->line, arg->col, 1, "Type Mismatch", type_mismatch_detail(expected, arg->type));
        check_implicit_conversion(s, expected, arg);
        check_int_to_ptr_safety(s, expected, arg->type, arg);
    }
    return e->type = *ct.sub;
}

static Type sema_invoke_expr(Sema *s, Expr *e)
{
    Type ct = sema_expr(s, e->v.invoke.callee);
    Type ret = type_make(TY_ANY);
    ParamList args = {0};
    args.count = e->v.invoke.args.count;
    args.cap = e->v.invoke.args.count;
    if (args.count > 0)
    {
        args.items = (Param *)kn_malloc(sizeof(Param) * (size_t)args.count);
        for (int i = 0; i < args.count; i++)
        {
            Type at = sema_expr(s, e->v.invoke.args.items[i]);
            args.items[i].type = at;
            args.items[i].name = "";
            args.items[i].src = s->src;
        }
    }
    if (ct.callable == 1) return sema_typed_invoke(s, e, ct);
    if (is_block_object_type(ct))
        sema_error(s, e->line, e->col, 1, "Invalid Call", "Block object must use Run/Jump APIs");
    else if (!is_function_object_type(s, ct))
        sema_error(s, e->line, e->col, 1, "Invalid Call", "Call target is not a function object");
    else if (e->v.invoke.callee->kind == EXPR_FUNC_REF &&
             e->v.invoke.callee->v.func_ref.builtin_id != KN_BUILTIN_NONE)
    {
        if (call_has_named_args(&e->v.invoke.arg_names))
            sema_error(s, e->line, e->col, 1, "Invalid Named Argument", "Named arguments are not supported for this callable");
        KnBuiltinKind bk = (KnBuiltinKind)e->v.invoke.callee->v.func_ref.builtin_id;
        return lower_invoke_builtin_ref(s, e, bk, &args);
    }
    else if (e->v.invoke.callee->kind == EXPR_VAR)
    {
        VarSym *v = scope_find(s->scope, e->v.invoke.callee->v.var.name);
        if (v && v->origin)
        {
            if (v->origin->kind == EXPR_FUNC_REF &&
                v->origin->v.func_ref.builtin_id != KN_BUILTIN_NONE)
            {
                if (call_has_named_args(&e->v.invoke.arg_names))
                    sema_error(s, e->line, e->col, 1, "Invalid Named Argument", "Named arguments are not supported for this callable");
                KnBuiltinKind bk = (KnBuiltinKind)v->origin->v.func_ref.builtin_id;
                return lower_invoke_builtin_ref(s, e, bk, &args);
            }
            if (v->origin->kind == EXPR_FUNC_REF && v->origin->v.func_ref.qname)
            {
                Func *fs = functable_find(&s->funcs, v->origin->v.func_ref.qname);
                if (fs)
                {
                    const char **param_names = alloc_param_names_from_paramlist(&fs->params);
                    (void)prepare_call_args(s, e->line, e->col, &e->v.invoke.args, &e->v.invoke.arg_names,
                                            &args, fs->is_variadic,
                                            fs->params.items, fs->params.count,
                                            param_names, fs->name, 1, 1);
                    retype_prepared_args(s, &e->v.invoke.args, &args, fs->params.items, fs->params.count,
                                         "Default literal requires parameter type");
                    if (param_names) kn_free((void *)param_names);
                    for (int i = 0; i < fs->params.count; i++)
                    {
                        Type pt = fs->params.items[i].type;
                        Type at = args.items[i].type;
                        check_int_to_ptr_safety(s, pt, at, e->v.invoke.args.items[i]);
                        if (!type_assignable(s, pt, at))
                            sema_error(s, e->v.invoke.args.items[i]->line, e->v.invoke.args.items[i]->col, 1, "Type Mismatch", type_mismatch_detail(pt, at));
                    }
                    check_call_safety(s, fs->safety, e->line, e->col, 1);
                    ret = fs->ret_type;
                }
            }
            else if (v->origin->kind == EXPR_ANON_FUNC)
            {
                const char **param_names = alloc_param_names_from_params(v->origin->v.anon_func.params,
                                                                         v->origin->v.anon_func.param_count);
                (void)prepare_call_args(s, e->line, e->col, &e->v.invoke.args, &e->v.invoke.arg_names,
                                        &args, 0, v->origin->v.anon_func.params,
                                        v->origin->v.anon_func.param_count, param_names,
                                        e->v.invoke.callee->v.var.name, 1, 1);
                retype_prepared_args(s, &e->v.invoke.args, &args, v->origin->v.anon_func.params,
                                     v->origin->v.anon_func.param_count,
                                     "Default literal requires parameter type");
                if (param_names) kn_free((void *)param_names);
                for (int i = 0; i < v->origin->v.anon_func.param_count; i++)
                {
                    Type pt = v->origin->v.anon_func.params[i].type;
                    Type at = args.items[i].type;
                    check_int_to_ptr_safety(s, pt, at, e->v.invoke.args.items[i]);
                    if (!type_assignable(s, pt, at))
                        sema_error(s, e->v.invoke.args.items[i]->line, e->v.invoke.args.items[i]->col, 1, "Type Mismatch", type_mismatch_detail(pt, at));
                }
                check_call_safety(s, v->origin->v.anon_func.safety, e->line, e->col, 1);
                ret = v->origin->v.anon_func.ret_type;
            }
        }
    }
    e->type = ret;
    return e->type;
}

static Type sema_new_expr(Sema *s, Expr *e)
{
    if (sema_is_freestanding_core())
        sema_error(s, e->line, e->col, 1, "Freestanding Core", "New is not available in freestanding core");
    if (e->v.new_expr.array_element)
    {
        Type elem = *e->v.new_expr.array_element;
        validate_type_ref(s, &elem, e->line, e->col, 0);
        if (elem.kind == TY_VOID || elem.kind == TY_UNKNOWN)
            sema_error(s, e->line, e->col, 1, "Invalid Type", "Invalid array element type");
        if (s->strict_null && !sema_knows_standard_module(s, s->current_unit) && is_nullable_reference(elem) && !elem.nullable)
            sema_error(s, e->line, e->col, 1, "Invalid Array Initialization",
                       "New reference arrays require nullable elements under --strict-null");
        Type length = sema_expr(s, e->v.new_expr.args.items[0]);
        if (!is_integer_kind(length.kind))
            sema_error(s, e->line, e->col, 1, "Type Mismatch", "Array length must be an integer");
        e->type = type_array_of(elem, -1);
        return e->type;
    }
    ClassDecl *c = 0;
    if (e->type.kind == TY_CLASS && e->v.new_expr.class_name && name_has_dot(e->v.new_expr.class_name))
        c = find_class(s, e->v.new_expr.class_name);
    if (!c)
        c = find_visible_class(s, e->v.new_expr.class_name);
    if (!c)
    {
        sema_error(s, e->line, e->col, 1, "Unknown Type", "Class not found");
        e->type = type_make(TY_UNKNOWN);
        return e->type;
    }
    if (c->is_static_class)
        sema_error(s, e->line, e->col, 1, "Invalid New", "Cannot instantiate static class");
    if (c->is_abstract)
        sema_error(s, e->line, e->col, 1, "Invalid New", "Cannot instantiate abstract class");
    // resolve ctor by params
    ParamList params = {0};
    params.count = e->v.new_expr.args.count;
    params.cap = e->v.new_expr.args.count;
    if (params.count > 0)
    {
        params.items = (Param *)kn_malloc(sizeof(Param) * (size_t)params.count);
        for (int i = 0; i < params.count; i++)
        {
            Type at = sema_expr(s, e->v.new_expr.args.items[i]);
            params.items[i].type = at;
            params.items[i].name = "";
            params.items[i].src = s->src;
        }
    }
    int ctor_index = -1;
    int ambiguous_ctor = 0;
    bool has_explicit_ctor = class_has_explicit_ctor(c);
    Method *ctor = find_ctor(s, c, &e->v.new_expr.args, &e->v.new_expr.arg_names, &params, &ctor_index, &ambiguous_ctor);
    if (ambiguous_ctor)
        sema_error(s, e->line, e->col, 1, "Ambiguous Method", "Multiple overloaded methods match this call");
    else if (!ctor && (has_explicit_ctor || params.count > 0))
        sema_error(s, e->line, e->col, 1, "Constructor", "Constructor not found");
    if (ctor)
    {
        const char **param_names = alloc_param_names_from_paramlist(&ctor->params);
        (void)prepare_call_args(s, e->line, e->col, &e->v.new_expr.args, &e->v.new_expr.arg_names,
                                &params, ctor->is_variadic, ctor->params.items, ctor->params.count,
                                param_names, c->name, 1, 1);
        retype_prepared_args(s, &e->v.new_expr.args, &params, ctor->params.items, ctor->params.count,
                             "Default literal requires parameter type");
        if (param_names) kn_free((void *)param_names);
        for (int i = 0; i < ctor->params.count; i++)
        {
            Type pt = ctor->params.items[i].type;
            Type at = params.items[i].type;
            check_int_to_ptr_safety(s, pt, at, e->v.new_expr.args.items[i]);
            check_implicit_conversion(s, pt, e->v.new_expr.args.items[i]);
        }
        check_call_safety(s, ctor->safety, e->line, e->col, 1);
    }
    e->v.new_expr.ctor_index = ctor_index;
    e->v.new_expr.class_name = class_qname(c);
    e->type = type_class(class_qname(c));
    return e->type;
}

static bool sema_try_member_block_builtin(Sema *s, Expr *e, const Type *rt, ParamList *args)
{
    if (is_block_object_type(*rt))
    {
        if (kn_strcmp(e->v.member_call.name, "Run") == 0)
        {
            if (sema_is_freestanding_core())
                sema_error(s, e->line, e->col, 1, "Freestanding Core", "Block runtime is not available in freestanding core");
            (void)remap_named_args(s, e->line, e->col, &e->v.member_call.args, &e->v.member_call.arg_names,
                                   args, 0, 0);
            if (e->v.member_call.args.count != 0)
                sema_error_arg_count_named(s, e->line, e->col, 1, "Run", 0);
            e->v.member_call.builtin_id = KN_BUILTIN_BLOCK_RUN;
            e->type = type_make(TY_VOID);
            return true;
        }
        if (kn_strcmp(e->v.member_call.name, "Jump") == 0)
        {
            if (sema_is_freestanding_core())
                sema_error(s, e->line, e->col, 1, "Freestanding Core", "Block runtime is not available in freestanding core");
            static const char *param_names[] = { "target" };
            (void)remap_named_args(s, e->line, e->col, &e->v.member_call.args, &e->v.member_call.arg_names,
                                   args, 1, param_names);
            if (e->v.member_call.args.count != 1)
                sema_error_arg_count_named(s, e->line, e->col, 1, "Jump", 1);
            if (e->v.member_call.args.count == 1 && !is_integer_kind(args->items[0].type.kind))
                sema_error_type_must_be_named(s, e->v.member_call.args.items[0]->line, e->v.member_call.args.items[0]->col, 1, "Jump", "target", "integer ip");
            e->v.member_call.builtin_id = KN_BUILTIN_BLOCK_JUMP;
            e->type = type_make(TY_VOID);
            return true;
        }
        if (kn_strcmp(e->v.member_call.name, "RunUntil") == 0)
        {
            if (sema_is_freestanding_core())
                sema_error(s, e->line, e->col, 1, "Freestanding Core", "Block runtime is not available in freestanding core");
            static const char *param_names[] = { "target" };
            (void)remap_named_args(s, e->line, e->col, &e->v.member_call.args, &e->v.member_call.arg_names,
                                   args, 1, param_names);
            if (e->v.member_call.args.count != 1)
                sema_error_arg_count_named(s, e->line, e->col, 1, "RunUntil", 1);
            if (e->v.member_call.args.count == 1 && !is_integer_kind(args->items[0].type.kind))
                sema_error_type_must_be_named(s, e->v.member_call.args.items[0]->line, e->v.member_call.args.items[0]->col, 1, "RunUntil", "target", "integer ip");
            e->v.member_call.builtin_id = KN_BUILTIN_BLOCK_RUN_UNTIL;
            e->type = type_make(TY_VOID);
            return true;
        }
        if (kn_strcmp(e->v.member_call.name, "JumpAndRunUntil") == 0)
        {
            if (sema_is_freestanding_core())
                sema_error(s, e->line, e->col, 1, "Freestanding Core", "Block runtime is not available in freestanding core");
            static const char *param_names[] = { "start", "end" };
            (void)remap_named_args(s, e->line, e->col, &e->v.member_call.args, &e->v.member_call.arg_names,
                                   args, 2, param_names);
            if (e->v.member_call.args.count != 2)
                sema_error_arg_count_named(s, e->line, e->col, 1, "JumpAndRunUntil", 2);
            if (e->v.member_call.args.count >= 1 && !is_integer_kind(args->items[0].type.kind))
                sema_error_type_must_be_named(s, e->v.member_call.args.items[0]->line, e->v.member_call.args.items[0]->col, 1, "JumpAndRunUntil", "start", "integer ip");
            if (e->v.member_call.args.count >= 2 && !is_integer_kind(args->items[1].type.kind))
                sema_error_type_must_be_named(s, e->v.member_call.args.items[1]->line, e->v.member_call.args.items[1]->col, 1, "JumpAndRunUntil", "end", "integer ip");
            e->v.member_call.builtin_id = KN_BUILTIN_BLOCK_JUMP_AND_RUN_UNTIL;
            e->type = type_make(TY_VOID);
            return true;
        }
    }

    return false;
}

static bool sema_try_member_common_builtin(Sema *s, Expr *e, const Type *rt)
{
    if (kn_strcmp(e->v.member_call.name, "TypeOf") == 0)
    {
        if (e->v.member_call.args.count != 0)
            sema_error_arg_count_named(s, e->line, e->col, 1, "TypeOf", 0);
        const char *tn = type_name(*rt);
        e->kind = EXPR_STRING;
        e->v.str_val.ptr = tn;
        e->v.str_val.len = (int)kn_strlen(tn);
        e->type = type_make(TY_STRING);
        return true;
    }

    if (kn_strcmp(e->v.member_call.name, "IsNull") == 0)
    {
        if (e->v.member_call.args.count != 0)
            sema_error_arg_count_named(s, e->line, e->col, 1, "IsNull", 0);
        e->v.member_call.builtin_id = KN_BUILTIN_IO_ANY_ISNULL;
        e->type = type_make(TY_BOOL);
        return true;
    }
    if (kn_strcmp(e->v.member_call.name, "ToString") == 0)
    {
        if (e->v.member_call.args.count != 0)
            sema_error_arg_count_named(s, e->line, e->col, 1, "ToString", 0);
        e->v.member_call.builtin_id = KN_BUILTIN_IO_ANY_TOSTRING;
        e->type = type_make(TY_STRING);
        return true;
    }
    if (kn_strcmp(e->v.member_call.name, "Equals") == 0)
    {
        if (e->v.member_call.args.count != 1)
            sema_error_arg_count_named(s, e->line, e->col, 1, "Equals", 1);
        e->v.member_call.builtin_id = KN_BUILTIN_IO_ANY_EQUALS;
        e->type = type_make(TY_BOOL);
        return true;
    }
    if (kn_strcmp(e->v.member_call.name, "TypeName") == 0)
    {
        if (e->v.member_call.args.count != 0)
            sema_error_arg_count_named(s, e->line, e->col, 1, "TypeName", 0);
        e->v.member_call.builtin_id = KN_BUILTIN_IO_ANY_TYPENAME;
        e->type = type_make(TY_STRING);
        return true;
    }

    return false;
}

static bool sema_try_member_any_builtin(Sema *s, Expr *e, const Type *rt)
{
    if (rt->kind == TY_ANY)
    {
        if (kn_strcmp(e->v.member_call.name, "Tag") == 0)
        {
            if (e->v.member_call.args.count != 0)
                sema_error_arg_count_named(s, e->line, e->col, 1, "Tag", 0);
            e->v.member_call.builtin_id = KN_BUILTIN_IO_ANY_TAG;
            e->type = type_make(TY_INT);
            return true;
        }
        if (kn_strcmp(e->v.member_call.name, "IsNumber") == 0)
        {
            if (e->v.member_call.args.count != 0)
                sema_error_arg_count_named(s, e->line, e->col, 1, "IsNumber", 0);
            e->v.member_call.builtin_id = KN_BUILTIN_IO_ANY_ISNUMBER;
            e->type = type_make(TY_BOOL);
            return true;
        }
        if (kn_strcmp(e->v.member_call.name, "IsPointer") == 0)
        {
            if (e->v.member_call.args.count != 0)
                sema_error_arg_count_named(s, e->line, e->col, 1, "IsPointer", 0);
            e->v.member_call.builtin_id = KN_BUILTIN_IO_ANY_ISPOINTER;
            e->type = type_make(TY_BOOL);
            return true;
        }
        if (kn_strcmp(e->v.member_call.name, "IsInt") == 0)
        {
            if (e->v.member_call.args.count != 0)
                sema_error_arg_count_named(s, e->line, e->col, 1, "IsInt", 0);
            e->v.member_call.builtin_id = KN_BUILTIN_IO_ANY_ISINT;
            e->type = type_make(TY_BOOL);
            return true;
        }
        if (kn_strcmp(e->v.member_call.name, "IsFloat") == 0)
        {
            if (e->v.member_call.args.count != 0)
                sema_error_arg_count_named(s, e->line, e->col, 1, "IsFloat", 0);
            e->v.member_call.builtin_id = KN_BUILTIN_IO_ANY_ISFLOAT;
            e->type = type_make(TY_BOOL);
            return true;
        }
        if (kn_strcmp(e->v.member_call.name, "IsString") == 0)
        {
            if (e->v.member_call.args.count != 0)
                sema_error_arg_count_named(s, e->line, e->col, 1, "IsString", 0);
            e->v.member_call.builtin_id = KN_BUILTIN_IO_ANY_ISSTRING;
            e->type = type_make(TY_BOOL);
            return true;
        }
        if (kn_strcmp(e->v.member_call.name, "IsBool") == 0)
        {
            if (e->v.member_call.args.count != 0)
                sema_error_arg_count_named(s, e->line, e->col, 1, "IsBool", 0);
            e->v.member_call.builtin_id = KN_BUILTIN_IO_ANY_ISBOOL;
            e->type = type_make(TY_BOOL);
            return true;
        }
        if (kn_strcmp(e->v.member_call.name, "IsChar") == 0)
        {
            if (e->v.member_call.args.count != 0)
                sema_error_arg_count_named(s, e->line, e->col, 1, "IsChar", 0);
            e->v.member_call.builtin_id = KN_BUILTIN_IO_ANY_ISCHAR;
            e->type = type_make(TY_BOOL);
            return true;
        }
        if (kn_strcmp(e->v.member_call.name, "IsObject") == 0)
        {
            if (e->v.member_call.args.count != 0)
                sema_error_arg_count_named(s, e->line, e->col, 1, "IsObject", 0);
            e->v.member_call.builtin_id = KN_BUILTIN_IO_ANY_ISOBJECT;
            e->type = type_make(TY_BOOL);
            return true;
        }
    }

    return false;
}

static bool sema_try_member_string_array_builtin(Sema *s, Expr *e, const Type *rt, ParamList *args)
{
    if (rt->kind == TY_STRING && kn_strcmp(e->v.member_call.name, "ToChars") == 0)
    {
        if (e->v.member_call.args.count != 0)
            sema_error_arg_count_named(s, e->line, e->col, 1, "ToChars", 0);
        if (sema_is_freestanding_core())
            sema_error(s, e->line, e->col, 1, "Freestanding Core", "ToChars requires allocation and is not available in freestanding core");
        e->v.member_call.builtin_id = KN_BUILTIN_IO_STRING_TOCHARS;
        e->type = type_array(TY_CHAR, -1);
        return true;
    }

    if (rt->kind == TY_STRING && kn_strcmp(e->v.member_call.name, "Length") == 0)
    {
        if (e->v.member_call.args.count != 0)
            sema_error_arg_count_named(s, e->line, e->col, 1, "Length", 0);
        e->v.member_call.builtin_id = KN_BUILTIN_IO_STRING_LENGTH;
        e->type = type_make(TY_INT);
        return true;
    }

    if (rt->kind == TY_STRING && kn_strcmp(e->v.member_call.name, "Index") == 0)
    {
        if (e->v.member_call.args.count != 1)
            sema_error_arg_count_named(s, e->line, e->col, 1, "Index", 1);
        if (e->v.member_call.args.count == 0)
        {
            e->v.member_call.builtin_id = KN_BUILTIN_STRING_INDEX;
            e->type = type_make(TY_CHAR);
            return true;
        }
        Type idx_type = args->items[0].type;
        if (!is_integer_kind(idx_type.kind))
            sema_error_type_must_be_named(s, e->v.member_call.args.items[0]->line, e->v.member_call.args.items[0]->col, 1, "Index", "argument", "integer");
        e->v.member_call.builtin_id = KN_BUILTIN_STRING_INDEX;
        e->type = type_make(TY_CHAR);
        return true;
    }

    if (rt->kind == TY_ARRAY && kn_strcmp(e->v.member_call.name, "Length") == 0)
    {
        if (e->v.member_call.args.count != 0)
            sema_error_arg_count_named(s, e->line, e->col, 1, "Length", 0);
        e->v.member_call.builtin_id = KN_BUILTIN_ARRAY_LENGTH;
        e->type = type_make(TY_INT);
        return true;
    }
    if (rt->kind == TY_ARRAY && kn_strcmp(e->v.member_call.name, "Index") == 0)
    {
        if (e->v.member_call.args.count != 1)
            sema_error_arg_count_named(s, e->line, e->col, 1, "Index", 1);
        if (e->v.member_call.args.count == 0)
        {
            e->type = type_immediate_elem(*rt);
            return true;
        }
        if (e->v.member_call.args.count == 1 && !is_integer_kind(args->items[0].type.kind))
            sema_error_type_must_be_named(s, e->line, e->col, 1, "Index", "argument", "integer");
        Expr *recv_expr = e->v.member_call.recv;
        Expr *idx_expr = e->v.member_call.args.items[0];
        e->kind = EXPR_INDEX;
        e->v.index.recv = recv_expr;
        e->v.index.index = idx_expr;
        e->type = type_immediate_elem(*rt);
        return true;
    }
    if (rt->kind == TY_ARRAY && kn_strcmp(e->v.member_call.name, "Add") == 0)
    {
        if (sema_is_freestanding_core())
            sema_error(s, e->line, e->col, 1, "Freestanding Core", "Dynamic array Add requires freestanding gc runtime");
        if (e->v.member_call.args.count != 1)
            sema_error_arg_count_named(s, e->line, e->col, 1, "Add", 1);
        if (e->v.member_call.args.count == 1)
        {
            Type elem = type_immediate_elem(*rt);
            Type at = sema_expr_with_expected(s, e->v.member_call.args.items[0], elem,
                                              "Default literal requires array element type");
            if (!type_assignable(s, elem, at))
                sema_error(s, e->v.member_call.args.items[0]->line, e->v.member_call.args.items[0]->col, 1,
                           "Type Mismatch", type_mismatch_detail(elem, at));
            check_implicit_conversion(s, elem, e->v.member_call.args.items[0]);
        }
        e->v.member_call.builtin_id = KN_BUILTIN_ARRAY_ADD;
        e->type = *rt;
        if (e->type.array_len >= 0)
            e->type.array_len += 1;
        return true;
    }

    return false;
}

static bool sema_try_member_dict_builtin(Sema *s, Expr *e, const Type *rt, ParamList *args)
{
    if (rt->kind == TY_CLASS && rt->name && kn_strcmp(rt->name, "IO.Collection.dict") == 0)
    {
        if (kn_strcmp(e->v.member_call.name, "Set") == 0)
        {
            if (e->v.member_call.args.count != 2)
                sema_error_arg_count_named(s, e->line, e->col, 1, "Set", 2);
            if (e->v.member_call.args.count >= 1 && !type_assignable(s, type_make(TY_STRING), args->items[0].type))
                sema_error_type_must_be_named(s, e->v.member_call.args.items[0]->line, e->v.member_call.args.items[0]->col, 1, "Set", "key", "string");
            e->v.member_call.builtin_id = KN_BUILTIN_IO_DICT_SET;
            e->type = type_make(TY_VOID);
            lower_member_builtin_to_call(e);
            return true;
        }
        if (kn_strcmp(e->v.member_call.name, "Fetch") == 0)
        {
            if (e->v.member_call.args.count != 1)
                sema_error_arg_count_named(s, e->line, e->col, 1, "Fetch", 1);
            if (e->v.member_call.args.count == 1 && !type_assignable(s, type_make(TY_STRING), args->items[0].type))
                sema_error_type_must_be_named(s, e->v.member_call.args.items[0]->line, e->v.member_call.args.items[0]->col, 1, "Fetch", "key", "string");
            e->v.member_call.builtin_id = KN_BUILTIN_IO_DICT_GET;
            e->type = type_make(TY_ANY);
            lower_member_builtin_to_call(e);
            return true;
        }
        if (kn_strcmp(e->v.member_call.name, "Contains") == 0)
        {
            if (e->v.member_call.args.count != 1)
                sema_error_arg_count_named(s, e->line, e->col, 1, "Contains", 1);
            if (e->v.member_call.args.count == 1 && !type_assignable(s, type_make(TY_STRING), args->items[0].type))
                sema_error_type_must_be_named(s, e->v.member_call.args.items[0]->line, e->v.member_call.args.items[0]->col, 1, "Contains", "key", "string");
            e->v.member_call.builtin_id = KN_BUILTIN_IO_DICT_CONTAINS;
            e->type = type_make(TY_BOOL);
            lower_member_builtin_to_call(e);
            return true;
        }
        if (kn_strcmp(e->v.member_call.name, "TryFetch") == 0)
        {
            if (e->v.member_call.args.count != 2)
                sema_error_arg_count_named(s, e->line, e->col, 1, "TryFetch", 2);
            if (e->v.member_call.args.count >= 1 && !type_assignable(s, type_make(TY_STRING), args->items[0].type))
                sema_error_type_must_be_named(s, e->v.member_call.args.items[0]->line, e->v.member_call.args.items[0]->col, 1, "TryFetch", "key", "string");
            e->v.member_call.builtin_id = KN_BUILTIN_IO_DICT_TRY_FETCH;
            e->type = type_make(TY_ANY);
            lower_member_builtin_to_call(e);
            return true;
        }
        if (kn_strcmp(e->v.member_call.name, "Clear") == 0)
        {
            if (e->v.member_call.args.count != 0)
                sema_error_arg_count_named(s, e->line, e->col, 1, "Clear", 0);
            e->v.member_call.builtin_id = KN_BUILTIN_IO_DICT_CLEAR;
            e->type = type_make(TY_VOID);
            lower_member_builtin_to_call(e);
            return true;
        }
        if (kn_strcmp(e->v.member_call.name, "Count") == 0)
        {
            if (e->v.member_call.args.count != 0)
                sema_error_arg_count_named(s, e->line, e->col, 1, "Count", 0);
            e->v.member_call.builtin_id = KN_BUILTIN_IO_DICT_COUNT;
            e->type = type_make(TY_INT);
            lower_member_builtin_to_call(e);
            return true;
        }
        if (kn_strcmp(e->v.member_call.name, "Remove") == 0)
        {
            if (e->v.member_call.args.count != 1)
                sema_error_arg_count_named(s, e->line, e->col, 1, "Remove", 1);
            if (e->v.member_call.args.count == 1 && !type_assignable(s, type_make(TY_STRING), args->items[0].type))
                sema_error_type_must_be_named(s, e->v.member_call.args.items[0]->line, e->v.member_call.args.items[0]->col, 1, "Remove", "key", "string");
            e->v.member_call.builtin_id = KN_BUILTIN_IO_DICT_REMOVE;
            e->type = type_make(TY_BOOL);
            lower_member_builtin_to_call(e);
            return true;
        }
        if (kn_strcmp(e->v.member_call.name, "IsEmpty") == 0)
        {
            if (e->v.member_call.args.count != 0)
                sema_error_arg_count_named(s, e->line, e->col, 1, "IsEmpty", 0);
            e->v.member_call.builtin_id = KN_BUILTIN_IO_DICT_IS_EMPTY;
            e->type = type_make(TY_BOOL);
            lower_member_builtin_to_call(e);
            return true;
        }
        if (kn_strcmp(e->v.member_call.name, "Keys") == 0)
        {
            if (e->v.member_call.args.count != 0)
                sema_error_arg_count_named(s, e->line, e->col, 1, "Keys", 0);
            e->v.member_call.builtin_id = KN_BUILTIN_IO_DICT_KEYS;
            e->type = type_class("IO.Collection.list");
            lower_member_builtin_to_call(e);
            return true;
        }
        if (kn_strcmp(e->v.member_call.name, "Values") == 0)
        {
            if (e->v.member_call.args.count != 0)
                sema_error_arg_count_named(s, e->line, e->col, 1, "Values", 0);
            e->v.member_call.builtin_id = KN_BUILTIN_IO_DICT_VALUES;
            e->type = type_class("IO.Collection.list");
            lower_member_builtin_to_call(e);
            return true;
        }
    }

    return false;
}

static bool sema_try_member_list_builtin(Sema *s, Expr *e, const Type *rt, ParamList *args)
{
    if (rt->kind == TY_CLASS && rt->name && kn_strcmp(rt->name, "IO.Collection.list") == 0)
    {
        if (kn_strcmp(e->v.member_call.name, "Add") == 0)
        {
            if (e->v.member_call.args.count != 1)
                sema_error_arg_count_named(s, e->line, e->col, 1, "Add", 1);
            e->v.member_call.builtin_id = KN_BUILTIN_IO_LIST_ADD;
            e->type = type_make(TY_VOID);
            lower_member_builtin_to_call(e);
            return true;
        }
        if (kn_strcmp(e->v.member_call.name, "Fetch") == 0)
        {
            if (e->v.member_call.args.count != 1)
                sema_error_arg_count_named(s, e->line, e->col, 1, "Fetch", 1);
            if (e->v.member_call.args.count == 1 && !is_integer_kind(args->items[0].type.kind))
                sema_error_type_must_be_named(s, e->v.member_call.args.items[0]->line, e->v.member_call.args.items[0]->col, 1, "Fetch", "index", "integer");
            e->v.member_call.builtin_id = KN_BUILTIN_IO_LIST_GET;
            e->type = type_make(TY_ANY);
            lower_member_builtin_to_call(e);
            return true;
        }
        if (kn_strcmp(e->v.member_call.name, "Set") == 0)
        {
            if (e->v.member_call.args.count != 2)
                sema_error_arg_count_named(s, e->line, e->col, 1, "Set", 2);
            if (e->v.member_call.args.count >= 1 && !is_integer_kind(args->items[0].type.kind))
                sema_error_type_must_be_named(s, e->v.member_call.args.items[0]->line, e->v.member_call.args.items[0]->col, 1, "Set", "index", "integer");
            e->v.member_call.builtin_id = KN_BUILTIN_IO_LIST_SET;
            e->type = type_make(TY_VOID);
            lower_member_builtin_to_call(e);
            return true;
        }
        if (kn_strcmp(e->v.member_call.name, "Insert") == 0)
        {
            if (e->v.member_call.args.count != 2)
                sema_error_arg_count_named(s, e->line, e->col, 1, "Insert", 2);
            if (e->v.member_call.args.count >= 1 && !is_integer_kind(args->items[0].type.kind))
                sema_error_type_must_be_named(s, e->v.member_call.args.items[0]->line, e->v.member_call.args.items[0]->col, 1, "Insert", "index", "integer");
            e->v.member_call.builtin_id = KN_BUILTIN_IO_LIST_INSERT;
            e->type = type_make(TY_VOID);
            lower_member_builtin_to_call(e);
            return true;
        }
        if (kn_strcmp(e->v.member_call.name, "TryFetch") == 0)
        {
            if (e->v.member_call.args.count != 2)
                sema_error_arg_count_named(s, e->line, e->col, 1, "TryFetch", 2);
            if (e->v.member_call.args.count >= 1 && !is_integer_kind(args->items[0].type.kind))
                sema_error_type_must_be_named(s, e->v.member_call.args.items[0]->line, e->v.member_call.args.items[0]->col, 1, "TryFetch", "index", "integer");
            e->v.member_call.builtin_id = KN_BUILTIN_IO_LIST_TRY_FETCH;
            e->type = type_make(TY_ANY);
            lower_member_builtin_to_call(e);
            return true;
        }
        if (kn_strcmp(e->v.member_call.name, "Count") == 0)
        {
            if (e->v.member_call.args.count != 0)
                sema_error_arg_count_named(s, e->line, e->col, 1, "Count", 0);
            e->v.member_call.builtin_id = KN_BUILTIN_IO_LIST_COUNT;
            e->type = type_make(TY_INT);
            lower_member_builtin_to_call(e);
            return true;
        }
        if (kn_strcmp(e->v.member_call.name, "EnsureCapacity") == 0)
        {
            if (e->v.member_call.args.count != 1)
                sema_error_arg_count_named(s, e->line, e->col, 1, "EnsureCapacity", 1);
            if (e->v.member_call.args.count == 1 && !is_integer_kind(args->items[0].type.kind))
                sema_error_type_must_be_named(s, e->v.member_call.args.items[0]->line, e->v.member_call.args.items[0]->col, 1, "EnsureCapacity", "minimum", "integer");
            e->v.member_call.builtin_id = KN_BUILTIN_IO_LIST_ENSURE_CAPACITY;
            e->type = type_make(TY_BOOL);
            lower_member_builtin_to_call(e);
            return true;
        }
        if (kn_strcmp(e->v.member_call.name, "Clear") == 0)
        {
            if (e->v.member_call.args.count != 0)
                sema_error_arg_count_named(s, e->line, e->col, 1, "Clear", 0);
            e->v.member_call.builtin_id = KN_BUILTIN_IO_LIST_CLEAR;
            e->type = type_make(TY_VOID);
            lower_member_builtin_to_call(e);
            return true;
        }
        if (kn_strcmp(e->v.member_call.name, "RemoveAt") == 0)
        {
            if (e->v.member_call.args.count != 1)
                sema_error_arg_count_named(s, e->line, e->col, 1, "RemoveAt", 1);
            if (e->v.member_call.args.count == 1 && !is_integer_kind(args->items[0].type.kind))
                sema_error_type_must_be_named(s, e->v.member_call.args.items[0]->line, e->v.member_call.args.items[0]->col, 1, "RemoveAt", "index", "integer");
            e->v.member_call.builtin_id = KN_BUILTIN_IO_LIST_REMOVE_AT;
            e->type = type_make(TY_ANY);
            lower_member_builtin_to_call(e);
            return true;
        }
        if (kn_strcmp(e->v.member_call.name, "Contains") == 0)
        {
            if (e->v.member_call.args.count != 1)
                sema_error_arg_count_named(s, e->line, e->col, 1, "Contains", 1);
            e->v.member_call.builtin_id = KN_BUILTIN_IO_LIST_CONTAINS;
            e->type = type_make(TY_BOOL);
            lower_member_builtin_to_call(e);
            return true;
        }
        if (kn_strcmp(e->v.member_call.name, "Pop") == 0)
        {
            if (e->v.member_call.args.count != 0)
                sema_error_arg_count_named(s, e->line, e->col, 1, "Pop", 0);
            e->v.member_call.builtin_id = KN_BUILTIN_IO_LIST_POP;
            e->type = type_make(TY_ANY);
            lower_member_builtin_to_call(e);
            return true;
        }
        if (kn_strcmp(e->v.member_call.name, "Peek") == 0)
        {
            if (e->v.member_call.args.count != 0)
                sema_error_arg_count_named(s, e->line, e->col, 1, "Peek", 0);
            e->v.member_call.builtin_id = KN_BUILTIN_IO_LIST_PEEK;
            e->type = type_make(TY_ANY);
            lower_member_builtin_to_call(e);
            return true;
        }
        if (kn_strcmp(e->v.member_call.name, "IndexOf") == 0)
        {
            if (e->v.member_call.args.count != 1)
                sema_error_arg_count_named(s, e->line, e->col, 1, "IndexOf", 1);
            e->v.member_call.builtin_id = KN_BUILTIN_IO_LIST_INDEX_OF;
            e->type = type_make(TY_INT);
            lower_member_builtin_to_call(e);
            return true;
        }
        if (kn_strcmp(e->v.member_call.name, "IsEmpty") == 0)
        {
            if (e->v.member_call.args.count != 0)
                sema_error_arg_count_named(s, e->line, e->col, 1, "IsEmpty", 0);
            e->v.member_call.builtin_id = KN_BUILTIN_IO_LIST_IS_EMPTY;
            e->type = type_make(TY_BOOL);
            lower_member_builtin_to_call(e);
            return true;
        }
    }

    return false;
}

static bool sema_try_member_set_builtin(Sema *s, Expr *e, const Type *rt, ParamList *args)
{
    if (rt->kind == TY_CLASS && rt->name && kn_strcmp(rt->name, "IO.Collection.set") == 0)
    {
        if (kn_strcmp(e->v.member_call.name, "Add") == 0)
        {
            if (e->v.member_call.args.count != 1)
                sema_error_arg_count_named(s, e->line, e->col, 1, "Add", 1);
            if (e->v.member_call.args.count == 1 && !type_assignable(s, type_make(TY_STRING), args->items[0].type))
                sema_error_type_must_be_named(s, e->v.member_call.args.items[0]->line, e->v.member_call.args.items[0]->col, 1, "Add", "value", "string");
            e->v.member_call.builtin_id = KN_BUILTIN_IO_SET_ADD;
            e->type = type_make(TY_VOID);
            lower_member_builtin_to_call(e);
            return true;
        }
        if (kn_strcmp(e->v.member_call.name, "Contains") == 0)
        {
            if (e->v.member_call.args.count != 1)
                sema_error_arg_count_named(s, e->line, e->col, 1, "Contains", 1);
            if (e->v.member_call.args.count == 1 && !type_assignable(s, type_make(TY_STRING), args->items[0].type))
                sema_error_type_must_be_named(s, e->v.member_call.args.items[0]->line, e->v.member_call.args.items[0]->col, 1, "Contains", "value", "string");
            e->v.member_call.builtin_id = KN_BUILTIN_IO_SET_CONTAINS;
            e->type = type_make(TY_BOOL);
            lower_member_builtin_to_call(e);
            return true;
        }
        if (kn_strcmp(e->v.member_call.name, "Count") == 0)
        {
            if (e->v.member_call.args.count != 0)
                sema_error_arg_count_named(s, e->line, e->col, 1, "Count", 0);
            e->v.member_call.builtin_id = KN_BUILTIN_IO_SET_COUNT;
            e->type = type_make(TY_INT);
            lower_member_builtin_to_call(e);
            return true;
        }
        if (kn_strcmp(e->v.member_call.name, "Remove") == 0)
        {
            if (e->v.member_call.args.count != 1)
                sema_error_arg_count_named(s, e->line, e->col, 1, "Remove", 1);
            if (e->v.member_call.args.count == 1 && !type_assignable(s, type_make(TY_STRING), args->items[0].type))
                sema_error_type_must_be_named(s, e->v.member_call.args.items[0]->line, e->v.member_call.args.items[0]->col, 1, "Remove", "value", "string");
            e->v.member_call.builtin_id = KN_BUILTIN_IO_SET_REMOVE;
            e->type = type_make(TY_BOOL);
            lower_member_builtin_to_call(e);
            return true;
        }
        if (kn_strcmp(e->v.member_call.name, "Clear") == 0)
        {
            if (e->v.member_call.args.count != 0)
                sema_error_arg_count_named(s, e->line, e->col, 1, "Clear", 0);
            e->v.member_call.builtin_id = KN_BUILTIN_IO_SET_CLEAR;
            e->type = type_make(TY_VOID);
            lower_member_builtin_to_call(e);
            return true;
        }
        if (kn_strcmp(e->v.member_call.name, "IsEmpty") == 0)
        {
            if (e->v.member_call.args.count != 0)
                sema_error_arg_count_named(s, e->line, e->col, 1, "IsEmpty", 0);
            e->v.member_call.builtin_id = KN_BUILTIN_IO_SET_IS_EMPTY;
            e->type = type_make(TY_BOOL);
            lower_member_builtin_to_call(e);
            return true;
        }
        if (kn_strcmp(e->v.member_call.name, "Values") == 0)
        {
            if (e->v.member_call.args.count != 0)
                sema_error_arg_count_named(s, e->line, e->col, 1, "Values", 0);
            e->v.member_call.builtin_id = KN_BUILTIN_IO_SET_VALUES;
            e->type = type_class("IO.Collection.list");
            lower_member_builtin_to_call(e);
            return true;
        }
    }

    return false;
}

static Type sema_call_expr(Sema *s, Expr *e)
{
    VarSym *fv = scope_find(s->scope, e->v.call.name);
    ClassDecl *owner = NULL;
    int index = -1;
    Field *field = !fv && s->current_class
        ? find_field_hierarchy(s, s->current_class, e->v.call.name, &owner, &index) : NULL;
    if ((fv && is_function_object_type(s, fv->type)) || (field && field->type.callable == 1))
    {
        if (e->v.call.type_args.count > 0)
            sema_error(s, e->line, e->col, 1, "Invalid Generic Call", "Function object invocation does not accept generic type arguments");
        Expr *callee = new_expr(EXPR_VAR, e->line, e->col);
        callee->v.var.name = e->v.call.name;
        ExprList args = e->v.call.args;
        NameList arg_names = e->v.call.arg_names;
        e->kind = EXPR_INVOKE;
        e->v.invoke.callee = callee;
        e->v.invoke.args = args;
        e->v.invoke.arg_names = arg_names;
        return sema_expr(s, e);
    }

    const char *resolved_call_name = expand_local_symbol_alias(s, e->v.call.name);
    const KnStdFunc *std = resolve_std_by_local(s, resolved_call_name);
    // No longer auto-resolve builtin type names as conversions
    // Use [type](value) syntax instead
    if (std)
    {
        if (e->v.call.type_args.count > 0)
            sema_error(s, e->line, e->col, 1, "Invalid Generic Call", "Builtin function does not accept generic type arguments");
        if (call_has_named_args(&e->v.call.arg_names))
            sema_error(s, e->line, e->col, 1, "Invalid Named Argument", "Named arguments are not supported for this callable");
        if (std->kind == KN_BUILTIN_IO_ASYNC_RUN)
        {
            if (e->v.call.args.count != 1)
                sema_error_arg_count_named(s, e->line, e->col, 1, std->name, 1);
            if (e->v.call.args.count == 1)
            {
                Type at = sema_expr(s, e->v.call.args.items[0]);
                if (!is_async_task_type(at))
                    sema_error(s, e->line, e->col, 1, "Async Run", "IO.Async.Run expects IO.Async.Task");
                else if (e->v.call.args.items[0]->async_result_type.kind == TY_UNKNOWN)
                    sema_error(s, e->line, e->col, 1, "Async Run", "Task result type is not known here");
                e->v.call.builtin_id = (int)std->kind;
                e->type = e->v.call.args.items[0]->async_result_type;
                return e->type;
            }
        }
        if (std->kind == KN_BUILTIN_IO_ASYNC_SLEEP)
        {
            if (e->v.call.args.count != 1)
                sema_error_arg_count_named(s, e->line, e->col, 1, std->name, 1);
            if (e->v.call.args.count == 1)
            {
                Type at = sema_expr_with_expected(s, e->v.call.args.items[0], type_make(TY_INT), "Default literal requires parameter type");
                if (!type_assignable(s, type_make(TY_INT), at))
                    sema_error(s, e->v.call.args.items[0]->line, e->v.call.args.items[0]->col, 1, "Type Mismatch", type_mismatch_detail(type_make(TY_INT), at));
            }
            e->v.call.builtin_id = (int)std->kind;
            check_call_safety(s, std->safety, e->line, e->col, 1);
            return sema_mark_async_task_expr(e, type_make(TY_VOID));
        }
        if (std->kind == KN_BUILTIN_IO_ASYNC_YIELD)
        {
            if (e->v.call.args.count != 0)
                sema_error_arg_count_named(s, e->line, e->col, 1, std->name, 0);
            e->v.call.builtin_id = (int)std->kind;
            check_call_safety(s, std->safety, e->line, e->col, 1);
            return sema_mark_async_task_expr(e, type_make(TY_VOID));
        }
        Type conv_dst = type_make(TY_UNKNOWN);
        int is_conv = builtin_conv_target(std->kind, &conv_dst);
        int is_vararg = builtin_is_vararg(std->kind);
        if (!is_vararg && e->v.call.args.count != std->param_count)
            sema_error_arg_count_named(s, e->line, e->col, 1, std->name, std->param_count);
        for (int i = 0; i < e->v.call.args.count; i++)
        {
            Expr *arg = e->v.call.args.items[i];
            Type pt = is_vararg ? std->params[0] : std->params[i];
            Type at = sema_builtin_arg_with_expected(s, arg, pt, "Default literal requires parameter type",
                                                     std->kind, i);
            if (is_conv && at.kind == TY_PTR && is_integer_kind(conv_dst.kind))
                check_ptr_safety(s, arg->line, arg->col, 1, "Safe function cannot cast pointer to integer");
            check_int_to_ptr_safety(s, pt, at, arg);
            if (!type_assignable(s, pt, at))
                sema_error(s, arg->line, arg->col, 1, "Type Mismatch", type_mismatch_detail(pt, at));
            check_implicit_conversion(s, pt, arg);
        }
        e->v.call.builtin_id = (int)std->kind;
        e->type = std->ret_type;
        check_call_safety(s, std->safety, e->line, e->col, 1);
        return e->type;
    }

    // Check if user is trying to use old conversion syntax and provide helpful error
    if (is_builtin_type_name(e->v.call.name))
    {
        sema_error(s, e->line, e->col, 1, "Conversion Syntax Changed",
                   "Type conversion now use [type](value) syntax instead of type(value). "
                   "For example: [int](\"123\") instead of int(\"123\")");
        return type_make(TY_UNKNOWN);
    }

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

    if (kn_template_revision(s->metas->templates) >= 0)
    {
        const char *member = resolved_call_name;
        const char *unit = s->current_unit;
        int qualified = name_has_dot(resolved_call_name);
        if (qualified) unit = split_qualified_owner_member(resolved_call_name, &member);
        const char *symbol = 0;
        if (!qualified)
        {
            for (ClassDecl *c = s->current_class; c && !symbol; c = c->base ? find_class(s, c->base) : 0)
                symbol = specialize_call(s, e, c->unit, c->name, member, &args,
                                         &e->v.call.arg_names, &e->v.call.type_args);
        }
        if (!symbol && member)
            symbol = specialize_call(s, e, unit, 0, member, &args,
                                     &e->v.call.arg_names, &e->v.call.type_args);
        if (symbol)
            e->v.call.name = resolved_call_name = qualified ? join_qualified_name(unit, symbol) : symbol;
    }
    Func *fn = 0;
    int fn_ambiguous = 0;
    if (name_has_dot(resolved_call_name))
    {
        fn = functable_find_visible_qualified_call(&s->funcs, s, resolved_call_name,
                                                   &e->v.call.args, &e->v.call.arg_names,
                                                   &args, &e->v.call.type_args, &fn_ambiguous);
    }
    else
    {
        if (s->current_unit && s->current_unit[0])
            fn = functable_find_call_by_name_in_unit(&s->funcs, s, resolved_call_name,
                                                     &e->v.call.args, &e->v.call.arg_names,
                                                     &args, &e->v.call.type_args, s->current_unit, &fn_ambiguous);
        else
            fn = functable_find_call_by_name_without_unit(&s->funcs, s, resolved_call_name,
                                                          &e->v.call.args, &e->v.call.arg_names,
                                                          &args, &e->v.call.type_args, &fn_ambiguous);
    }
    if (fn_ambiguous)
    {
        sema_error(s, e->line, e->col, 1, "Ambiguous Call", "Multiple overloaded functions match this call");
    }
    if (!fn)
    {
        if (resolved_call_name != e->v.call.name && name_has_dot(resolved_call_name) &&
            e->v.call.type_args.count <= 0)
        {
            Expr *callee = build_qualified_symbol_expr(resolved_call_name, e->line, e->col);
            if (callee)
            {
                ExprList args = e->v.call.args;
                NameList arg_names = e->v.call.arg_names;
                e->kind = EXPR_INVOKE;
                e->v.invoke.callee = callee;
                e->v.invoke.args = args;
                e->v.invoke.arg_names = arg_names;
                return sema_expr(s, e);
            }
        }
        if (s->current_class && !name_has_dot(e->v.call.name))
        {
            Type mt = type_make(TY_UNKNOWN);
            if (sema_try_current_class_method_call(s, e, &mt))
                return mt;
        }
        if (find_scoped_symbol_module(s, e->v.call.name))
            sema_error(s, e->line, e->col, 1, "Scoped Symbol Required", "Imported symbol must be called with module or alias qualifier");
        else if (find_required_namespace_module_for_func(s, e->v.call.name))
            sema_error(s, e->line, e->col, 1, "Scoped Symbol Required", "Imported module function must be called with module or alias qualifier");
        else
            sema_error(s, e->line, e->col, 1, "Unknown Function", "Function not found");
        e->type = type_make(TY_UNKNOWN);
        return e->type;
    }

    if (func_is_generic_template(fn))
    {
        int explicit_count = e->v.call.type_args.count;
        Type *type_args = explicit_count
            ? copy_and_validate_type_args(s, &e->v.call.type_args, e->line, e->col)
            : infer_call_types(s, fn, &e->v.call.args, &args, &e->v.call.arg_names, e->line, e->col);
        if (!type_args) return e->type = type_make(TY_UNKNOWN);
        Func *inst = instantiate_generic_func(s, fn, type_args,
            explicit_count ? explicit_count : fn->type_param_count, e->line, e->col);
        if (!inst)
        {
            e->type = type_make(TY_UNKNOWN);
            return e->type;
        }
        fn = functable_find(&s->funcs, inst->qname ? inst->qname : inst->name);
        if (!fn)
        {
            sema_error(s, e->line, e->col, 1, "Generic Function", "Failed to resolve instantiated generic function");
            e->type = type_make(TY_UNKNOWN);
            return e->type;
        }
    }
    else if (e->v.call.type_args.count > 0)
    {
        sema_error(s, e->line, e->col, 1, "Invalid Generic Call", "Type arguments can only be used with generic functions");
    }

    {
        const char **param_names = alloc_param_names_from_paramlist(&fn->params);
        (void)prepare_call_args(s, e->line, e->col, &e->v.call.args, &e->v.call.arg_names,
                                0, fn->is_variadic,
                                fn->params.items, fn->params.count,
                                param_names, fn->name, 1, 1);
        if (param_names) kn_free((void *)param_names);
    }

    for (int i = 0; i < fn->params.count; i++)
    {
        Expr *arg = e->v.call.args.items[i];
        Type pt = fn->params.items[i].type;
        Type at = sema_expr_with_expected(s, arg, pt, "Default literal requires parameter type");
        check_int_to_ptr_safety(s, pt, at, arg);
        if (!type_assignable(s, pt, at))
            sema_error(s, arg->line, arg->col, 1, "Type Mismatch", type_mismatch_detail(pt, at));
        check_implicit_conversion(s, pt, arg);
    }
    check_call_safety(s, fn->safety, e->line, e->col, 1);
    if (fn->qname)
    {
        // Expected-type binding may visit the call again. Its name is now
        // the concrete symbol, so consume the template arguments once.
        e->v.call.name = fn->qname;
        if (fn->is_generic_instance) e->v.call.type_args.count = 0;
    }
    if (fn->is_async)
        return sema_mark_async_task_expr(e, fn->async_result_type);
    e->type = fn->ret_type;
    return e->type;
}

static Type sema_expr_impl(Sema *s, Expr *e)
{
    if (!e) return type_make(TY_UNKNOWN);
    switch (e->kind)
    {
    case EXPR_INT:
        e->type = type_make(TY_INT);
        return e->type;
    case EXPR_CHAR:
        e->type = type_make(TY_CHAR);
        return e->type;
    case EXPR_FLOAT:
        e->type = type_make(TY_FLOAT);
        return e->type;
    case EXPR_BOOL:
        e->type = type_make(TY_BOOL);
        return e->type;
    case EXPR_DEFAULT:
        if (e->typed_default)
        {
            validate_type_ref(s, &e->type, e->line, e->col, 1);
            if (e->type.kind == TY_VOID)
                sema_error(s, e->line, e->col, 1, "Default Literal", "Default literal requires a target type");
        }
        return e->type;
    case EXPR_NULL:
        e->type = type_make(TY_NULL);
        return e->type;
    case EXPR_STRING:
        e->type = type_make(TY_STRING);
        return e->type;
    case EXPR_PACKAGE:
        return sema_package_literal(s, e, type_make(TY_UNKNOWN), false);
    case EXPR_AWAIT:
    {
        if (!sema_is_in_async(s))
        {
            sema_error(s, e->line, e->col, 1, "Await Outside Async", "Await is only allowed inside Async Function");
            e->type = type_make(TY_UNKNOWN);
            return e->type;
        }
        Type awaited = sema_expr(s, e->v.await_expr.expr);
        if (!is_async_task_type(awaited))
        {
            sema_error(s, e->line, e->col, 1, "Await Requires Task", "Await operand must be IO.Async.Task");
            e->type = type_make(TY_UNKNOWN);
            return e->type;
        }
        if (e->v.await_expr.expr->async_result_type.kind == TY_UNKNOWN)
        {
            sema_error(s, e->line, e->col, 1, "Unknown Task Result", "Task result type is not known here");
            e->type = type_make(TY_UNKNOWN);
            return e->type;
        }
        e->type = e->v.await_expr.expr->async_result_type;
        return e->type;
    }
    case EXPR_VAR:
    {
        if (sema_try_lower_target_or_host_constant(s, e, e->v.var.name))
            return e->type;

        if (s->in_block_literal && s->block_records)
        {
            int ip = block_record_ip(s->block_records, e->v.var.name);
            if (ip >= 0)
            {
                e->kind = EXPR_INT;
                e->v.int_val = ip;
                e->type = type_make(TY_INT);
                return e->type;
            }
        }
        VarSym *v = resolve_value_name(s, e);
        if (v)
        {
            v->used = 1;
            e->type = v->type;
            e->async_result_type = v->async_result_type;
            return e->type;
        }
        Stmt *bound_constant = array_bound_constant(s, e->v.var.name);
        if (bound_constant)
        {
            e->type = bound_constant->v.var.type;
            return e->type;
        }
        {
            Type implicit_field = type_make(TY_UNKNOWN);
            if (sema_try_current_class_field_expr(s, e, &implicit_field))
            {
                if (e->kind != EXPR_VAR)
                    return sema_expr(s, e);
                return implicit_field;
            }
        }

        const char *resolved_name = expand_local_symbol_alias(s, e->v.var.name);
        Func *fn = 0;
        int fn_ambiguous = 0;
        int qualified = name_has_dot(resolved_name);
        const FuncNameIndex *index = qualified ? &s->funcs.symbols : &s->funcs.names;
        for (int i = funcindex_first(index, resolved_name); i >= 0; i = index->next[i])
        {
            Func *candidate = s->funcs.items[i];
            if (func_is_generic_template(candidate)) continue;
            if (qualified)
            {
                if (!module_accessible_by_namespace(s, candidate->unit)) continue;
            }
            else if (s->current_unit && s->current_unit[0])
            {
                if (!candidate->unit || kn_strcmp(candidate->unit, s->current_unit) != 0) continue;
            }
            else if (candidate->unit && candidate->unit[0]) continue;
            if (fn)
            {
                fn_ambiguous = 1;
                break;
            }
            fn = candidate;
        }
        if (fn)
        {
            if (fn_ambiguous)
            {
                sema_error(s, e->line, e->col, 1, "Ambiguous Function Reference", "Overloaded function reference requires an explicit unique symbol");
                e->type = type_make(TY_UNKNOWN);
                return e->type;
            }
            if (func_is_generic_template(fn))
            {
                sema_error(s, e->line, e->col, 1, "Generic Function", "Generic function reference requires explicit type arguments");
                e->type = type_make(TY_UNKNOWN);
                return e->type;
            }
            e->kind = EXPR_FUNC_REF;
            e->v.func_ref.qname = fn->qname ? fn->qname : fn->name;
            e->v.func_ref.builtin_id = KN_BUILTIN_NONE;
            e->type = type_class("IO.Type.Object.Function");
            return e->type;
        }

        const KnStdFunc *std_ref = 0;
        if (name_has_dot(resolved_name))
            std_ref = resolve_std_by_qualified_name(s, resolved_name);
        else
            std_ref = resolve_std_by_local(s, resolved_name);
        if (std_ref)
        {
            e->kind = EXPR_FUNC_REF;
            e->v.func_ref.qname = resolved_name;
            e->v.func_ref.builtin_id = (int)std_ref->kind;
            e->type = type_class("IO.Type.Object.Function");
            return e->type;
        }

        if (resolved_name != e->v.var.name && name_has_dot(resolved_name))
        {
            Expr *alias_expr = build_qualified_symbol_expr(resolved_name, e->line, e->col);
            if (alias_expr)
            {
                Expr rewritten = *alias_expr;
                kn_free(alias_expr);
                *e = rewritten;
                return sema_expr(s, e);
            }
        }

        if (find_scoped_symbol_module(s, e->v.var.name))
            sema_error(s, e->line, e->col, 1, "Scoped Symbol Required", "Imported symbol must be called with module or alias qualifier");
        else if (find_required_namespace_module_for_func(s, e->v.var.name))
            sema_error(s, e->line, e->col, 1, "Scoped Symbol Required", "Imported module function must be called with module or alias qualifier");
        else if (s->current_class && !name_has_dot(e->v.var.name))
        {
            int midx = -1;
            Method *sm = find_static_method_by_name(s->current_class, e->v.var.name, &midx);
            if (sm)
            {
                e->kind = EXPR_FUNC_REF;
                e->v.func_ref.qname = build_method_ref_qname(s->current_class, sm->name, midx);
                e->resolved_call.kind = KN_CALL_TARGET_STATIC_METHOD;
                e->resolved_call.owner = class_qname(s->current_class);
                e->resolved_call.method_index = midx;
                e->v.func_ref.builtin_id = KN_BUILTIN_NONE;
                e->type = function_signature(sm->ret_type, sm->params.items, sm->params.count,
                    sm->safety == SAFETY_UNSAFE || sm->is_async || sm->is_variadic);
                return e->type;
            }
            sema_error(s, e->line, e->col, 1, "Unknown Variable", "Variable not defined");
        }
        else
            sema_error(s, e->line, e->col, 1, "Unknown Variable", "Variable not defined");
        e->type = type_make(TY_UNKNOWN);
        return e->type;
    }
    case EXPR_FUNC_REF:
        if (e->type.callable) return e->type;
        e->type = type_class("IO.Type.Object.Function");
        return e->type;
    case EXPR_ANON_FUNC:
        return sema_anon_func_expr(s, e);
    case EXPR_BLOCK_LITERAL:
        return sema_block_literal_expr(s, e);
    case EXPR_INVOKE:
        return sema_invoke_expr(s, e);
    case EXPR_THIS:
    {
        if (!s->current_class || s->current_is_static)
            sema_error(s, e->line, e->col, 1, "Invalid This", "This is not available in static context");
        e->type = type_class(class_qname(s->current_class));
        return e->type;
    }
    case EXPR_BASE:
    {
        if (!s->current_class || s->current_is_static)
            sema_error(s, e->line, e->col, 1, "Invalid Base", "Base is not available in static context");
        if (!s->current_class->base)
            sema_error(s, e->line, e->col, 1, "Invalid Base", "Class has no base type");
        e->type = type_class(s->current_class->base);
        return e->type;
    }
    case EXPR_NEW:
        return sema_new_expr(s, e);
    case EXPR_MEMBER:
    {
        Expr *recv = e->v.member.recv;
        // Parser recovery can produce member access nodes with missing member name
        // (e.g. `IO.Console.`). Avoid crashing in sema; parser has already reported
        // an error for the missing identifier.
        if (!e->v.member.name || !recv)
        {
            e->type = type_make(TY_UNKNOWN);
            return e->type;
        }
        {
            const char *qname = build_qualified_call_name(s, e, 0);
            if (!qname)
                qname = build_qualified_call_name(s, recv, e->v.member.name);
            if (qname)
            {
                size_t unit_len = s->current_unit ? kn_strlen(s->current_unit) : 0;
                if (unit_len && !kn_strncmp(qname,s->current_unit,unit_len) &&
                    qname[unit_len]=='.' && !name_has_dot(qname+unit_len+1))
                {
                    const char *short_name=qname+unit_len+1;
                    VarSym *global=scope_find(s->global_scope,short_name);
                    if (global)
                    {
                        global->used=1;
                        e->kind=EXPR_VAR;
                        e->v.var.name=short_name;
                        e->unit_global=1;
                        e->async_result_type=global->async_result_type;
                        return e->type=global->type;
                    }
                }
                if (sema_try_lower_target_or_host_constant(s, e, qname))
                    return e->type;

                Func *qfn = functable_find_visible_qualified(&s->funcs, s, qname);
                if (qfn)
                {
                    e->kind = EXPR_FUNC_REF;
                    e->v.func_ref.qname = qfn && qfn->qname ? qfn->qname : qname;
                    e->v.func_ref.builtin_id = KN_BUILTIN_NONE;
                    e->type = type_class("IO.Type.Object.Function");
                    return e->type;
                }
                {
                    Func *hidden = functable_find(&s->funcs, qname);
                    if (hidden && hidden->unit && import_has_alias_for_module(s, hidden->unit))
                    {
                        sema_error(s, e->line, e->col, 1, "Scoped Symbol Required", "Imported module function must be called with module or alias qualifier");
                        e->type = type_make(TY_UNKNOWN);
                        return e->type;
                    }
                }

                const KnStdFunc *qstd = resolve_std_by_qualified_name(s, qname);
                if (qstd)
                {
                    e->kind = EXPR_FUNC_REF;
                    e->v.func_ref.qname = qname;
                    e->v.func_ref.builtin_id = (int)qstd->kind;
                    e->type = type_class("IO.Type.Object.Function");
                    return e->type;
                }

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
                        if (qc)
                        {
                            ClassDecl *owner = 0;
                            int field_index = -1;
                            Field *f = find_field_hierarchy(s, qc, fname, &owner, &field_index);
                            if (!f)
                            {
                                int midx = -1;
                                Method *sm = find_static_method_by_name(qc, fname, &midx);
                                if (sm)
                                {
                                    e->kind = EXPR_FUNC_REF;
                                    e->v.func_ref.qname = build_method_ref_qname(qc, sm->name, midx);
                                    e->resolved_call.kind = KN_CALL_TARGET_STATIC_METHOD;
                                    e->resolved_call.owner = class_qname(qc);
                                    e->resolved_call.method_index = midx;
                                    e->v.func_ref.builtin_id = KN_BUILTIN_NONE;
                                    e->type = function_signature(sm->ret_type, sm->params.items, sm->params.count,
                                        sm->safety == SAFETY_UNSAFE || sm->is_async || sm->is_variadic);
                                    return e->type;
                                }
                                Method *getter = find_property_getter_hierarchy(s, qc, fname, 1, NULL, NULL);
                                if (getter)
                                {
                                    rewrite_expr_to_property_call(e, recv, getter->name, NULL);
                                    return sema_expr(s, e);
                                }
                                sema_error(s, e->line, e->col, 1, "Unknown Field", "Field not found");
                                e->type = type_make(TY_UNKNOWN);
                                return e->type;
                            }
                            if (!f->is_static)
                            {
                                sema_error(s, e->line, e->col, 1, "Invalid Member", "Instance field requires class instance");
                                e->type = type_make(TY_UNKNOWN);
                                return e->type;
                            }
                            check_access(s, owner ? owner : qc, f->access, e->line, e->col);
                            e->v.member.is_static = 1;
                            e->v.member.static_type = owner ? class_qname(owner) : class_qname(qc);
                            e->v.member.field_index = field_index;
                            e->v.member.field_owner = owner ? class_qname(owner) : class_qname(qc);
                            e->type = f->type;
                            return e->type;
                        }
                    }
                }
            }
        }
        {
            Type property_type = type_make(TY_UNKNOWN);
            if (sema_try_rewrite_property_member_expr(s, e, &property_type))
                return property_type;
        }
        if (e->v.member.is_static && e->v.member.field_owner)
        {
            ClassDecl *owner = find_class(s, e->v.member.field_owner);
            if (!owner)
            {
                sema_error(s, e->line, e->col, 1, "Unknown Type", "Class not found");
                e->type = type_make(TY_UNKNOWN);
                return e->type;
            }
            ClassDecl *resolved_owner = 0;
            int field_index = -1;
            Field *f = find_field_hierarchy(s, owner, e->v.member.name, &resolved_owner, &field_index);
            if (!f)
            {
                sema_error(s, e->line, e->col, 1, "Unknown Field", "Field not found");
                e->type = type_make(TY_UNKNOWN);
                return e->type;
            }
            if (!f->is_static)
            {
                sema_error(s, e->line, e->col, 1, "Invalid Member", "Instance field requires class instance");
                e->type = type_make(TY_UNKNOWN);
                return e->type;
            }
            check_access(s, resolved_owner ? resolved_owner : owner, f->access, e->line, e->col);
            e->v.member.field_index = field_index;
            e->v.member.field_owner = resolved_owner ? class_qname(resolved_owner) : class_qname(owner);
            e->v.member.static_type = e->v.member.field_owner;
            e->type = f->type;
            return e->type;
        }
        Type rt = type_make(TY_UNKNOWN);
        Expr *block_origin = 0;
        {
            EnumDecl *en = resolve_enum_qual_expr(s, recv);
            if (en)
            {
                EnumItem *it = find_enum_item(en, e->v.member.name);
                if (!it)
                    sema_error(s, e->line, e->col, 1, "Unknown Enum Member", "Enum member not found");
                e->v.member.is_enum_const = 1;
                e->v.member.enum_value = it ? it->value : 0;
                e->v.member.enum_type = enum_qname(en);
                e->type = type_enum(enum_qname(en));
                return e->type;
            }
        }
        if (recv->kind == EXPR_VAR)
        {
            Type implicit_recv = type_make(TY_UNKNOWN);
            if (!scope_find(s->scope, recv->v.var.name) &&
                sema_try_current_class_field_expr(s, recv, &implicit_recv))
            {
                if (recv->kind == EXPR_VAR)
                {
                    e->type = implicit_recv;
                    return e->type;
                }
            }
        }
        if (recv->kind == EXPR_VAR)
        {
            VarSym *v = resolve_value_name(s, recv);
            if (!v)
            {
                sema_error(s, recv->line, recv->col, 1, "Unknown Variable", "Variable not defined");
                e->type = type_make(TY_UNKNOWN);
                return e->type;
            }
            v->used = 1;
            rt = recv->type = v->type;
            if (v && v->origin && v->origin->kind == EXPR_BLOCK_LITERAL)
                block_origin = v->origin;
        }
        else
        {
            rt = sema_expr(s, recv);
            if (recv->kind == EXPR_BLOCK_LITERAL)
                block_origin = recv;
        }

        if (is_block_object_type(rt) && block_origin && block_origin->kind == EXPR_BLOCK_LITERAL)
        {
            int ip = block_record_ip(&block_origin->v.block_lit.records, e->v.member.name);
            if (ip >= 0)
            {
                e->kind = EXPR_INT;
                e->v.int_val = ip;
                e->type = type_make(TY_INT);
                return e->type;
            }
        }
        if (rt.kind == TY_PACKAGE)
        {
            int field_index = -1;
            if (recv->kind == EXPR_VAR)
            {
                VarSym *pv = scope_find(s->scope, recv->v.var.name);
                if (pv)
                    field_index = package_field_alias_index(&pv->package_fields, e->v.member.name);
            }
            if (field_index < 0)
            {
                sema_error(s, e->line, e->col, 1, "Unknown Package Field", "Package field alias not found on this variable");
                e->type = type_make(TY_UNKNOWN);
                return e->type;
            }
            e->kind = EXPR_INDEX;
            e->v.index.recv = recv;
            e->v.index.index = make_int_literal_expr(e->line, e->col, field_index);
            e->v.index.package_index = field_index;
            return sema_expr(s, e);
        }
        if (rt.kind == TY_STRUCT)
        {
            StructDecl *sd = find_struct(s, rt.name);
            if (!sd)
            {
                sema_error(s, e->line, e->col, 1, "Unknown Type", "Struct not found");
                e->type = type_make(TY_UNKNOWN);
                return e->type;
            }
            int field_index = -1;
            Field *f = find_struct_field(sd, e->v.member.name, &field_index);
            if (!f)
            {
                sema_error(s, e->line, e->col, 1, "Unknown Field", "Field not found");
                e->type = type_make(TY_UNKNOWN);
                return e->type;
            }
            e->v.member.field_index = field_index;
            e->v.member.field_owner = struct_qname(sd);
            e->type = f->type;
            return e->type;
        }
        if (rt.kind != TY_CLASS)
        {
            sema_error(s, e->line, e->col, 1, "Invalid Member", "Member access requires class instance");
            e->type = type_make(TY_UNKNOWN);
            return e->type;
        }
        ClassDecl *c = find_class(s, rt.name);
        if (!c)
        {
            if (find_interface(s, rt.name))
                sema_error(s, e->line, e->col, 1, "Invalid Member", "Interface has no readable property with this name");
            else
                sema_error(s, e->line, e->col, 1, "Unknown Type", "Class not found");
            e->type = type_make(TY_UNKNOWN);
            return e->type;
        }
        ClassDecl *owner = 0;
        int field_index = -1;
        Field *f = find_field_hierarchy(s, c, e->v.member.name, &owner, &field_index);
        if (!f)
        {
            sema_error(s, e->line, e->col, 1, "Unknown Field", "Field not found");
            e->type = type_make(TY_UNKNOWN);
            return e->type;
        }
        if (f->is_static)
        {
            sema_error(s, e->line, e->col, 1, "Invalid Member", "Static field requires class name");
            e->v.member.is_static = 1;
            e->v.member.static_type = owner ? class_qname(owner) : class_qname(c);
        }
        check_access(s, owner, f->access, e->line, e->col);
        e->v.member.field_index = field_index;
        e->v.member.field_owner = owner ? class_qname(owner) : class_qname(c);
        e->type = f->type;
        return e->type;
    }
    case EXPR_ASSIGN:
    {
        Type property_type = type_make(TY_UNKNOWN);
        if (sema_try_rewrite_property_assign_expr(s, e, &property_type))
            return property_type;

        Expr *tgt = e->v.assign.target;
        Type vt;
        if (tgt->kind == EXPR_VAR)
        {
            VarSym *v = resolve_value_name(s, tgt);
            if (!v)
            {
                // Check if target is a delegate function
                Func *dfn = 0;
                if (name_has_dot(tgt->v.var.name))
                    dfn = functable_find_visible_qualified(&s->funcs, s, tgt->v.var.name);
                else
                {
                    if (s->current_unit && s->current_unit[0])
                        dfn = functable_find_by_name_in_unit(&s->funcs, tgt->v.var.name, s->current_unit);
                    else
                        dfn = functable_find_by_name_without_unit(&s->funcs, tgt->v.var.name);
                }
                if (dfn && dfn->is_delegate)
                {
                    // Delegate assignment: RHS must be Object.Function (or ptr for By C)
                    Type rhs = sema_expr(s, e->v.assign.value);
                    if (e->v.assign.value->kind == EXPR_FUNC_REF && e->v.assign.value->v.func_ref.qname)
                    {
                        Func *rhs_func = functable_find(&s->funcs, e->v.assign.value->v.func_ref.qname);
                        if (!rhs_func ||
                            !type_equal(dfn->ret_type, rhs_func->ret_type) ||
                            !params_equal(&dfn->params, &rhs_func->params))
                            sema_error(s, e->v.assign.value->line, e->v.assign.value->col, 1,
                                       "Type Mismatch", "Delegate assignment requires a matching function signature");
                    }
                    if (dfn->delegate_abi == KN_DELEGATE_ABI_C)
                    {
                        if (e->v.assign.value->kind != EXPR_FUNC_REF && rhs.kind != TY_NULL && rhs.kind != TY_PTR)
                            sema_error(s, e->v.assign.value->line, e->v.assign.value->col, 1,
                                       "Type Mismatch", "By C Delegate assignment requires a top-level function, raw pointer, or null");
                    }
                    else
                    {
                        if (!is_function_object_type(s, rhs) && rhs.kind != TY_NULL)
                            sema_error(s, e->v.assign.value->line, e->v.assign.value->col, 1,
                                       "Type Mismatch", "Delegate assignment requires Object.Function or null");
                    }
                    if (dfn->qname)
                        tgt->v.var.name = dfn->qname;
                    vt = type_class("IO.Type.Object.Function");
                    e->type = vt;
                    return e->type;
                }
                else if (dfn && !dfn->is_delegate)
                {
                    sema_error(s, e->line, e->col, 1, "Invalid Assignment",
                               "Cannot assign to a function with body; only Delegate functions are assignable");
                    vt = type_make(TY_UNKNOWN);
                }
                else
                {
                    Type implicit_target = type_make(TY_UNKNOWN);
                    if (sema_try_current_class_field_expr(s, tgt, &implicit_target))
                    {
                        if (tgt->kind != EXPR_VAR)
                            vt = sema_expr(s, tgt);
                        else
                            vt = implicit_target;
                    }
                    else
                    {
                        sema_error(s, e->line, e->col, 1, "Unknown Variable", "Assignment target not found");
                        vt = type_make(TY_UNKNOWN);
                    }
                }
            }
            else
            {
                if (v->is_const)
                sema_error(s, e->line, e->col, 1, "Const Assignment", "Cannot assign to const variable");
                vt = v->type;
            }
        }
        else if (tgt->kind == EXPR_MEMBER || tgt->kind == EXPR_INDEX ||
                 (tgt->kind == EXPR_UNARY && tgt->v.unary.op == TOK_STAR))
        {
            if (tgt->kind == EXPR_INDEX)
            {
                vt = sema_index_expr(s, tgt, e);
                if (e->kind == EXPR_MEMBER_CALL || vt.kind == TY_UNKNOWN) return vt;
            }
            else vt = sema_expr(s, tgt);
            if (tgt->kind == EXPR_MEMBER && tgt->v.member.is_enum_const)
                sema_error(s, tgt->line, tgt->col, 1, "Invalid Assignment", "Cannot assign to enum constant");
            if (tgt->kind == EXPR_MEMBER_CALL)
                sema_error(s, tgt->line, tgt->col, 1, "Invalid Assignment", "Property has no setter");
        }
        else
        {
            sema_error(s, e->line, e->col, 1, "Invalid Assignment", "Target is not assignable");
            vt = type_make(TY_UNKNOWN);
        }
        Type rhs = sema_expr_with_expected(s, e->v.assign.value, vt, "Default literal requires assignment target type");
        if (is_async_task_type(vt) && tgt->kind == EXPR_VAR)
        {
            VarSym *task = scope_find(s->scope, tgt->v.var.name);
            if (task && task->async_result_type.kind != TY_UNKNOWN &&
                !type_equal(task->async_result_type, e->v.assign.value->async_result_type))
                sema_error(s, e->line, e->col, 1, "Task Result Mismatch", "Task assignment must preserve its result type");
        }
        check_int_to_ptr_safety(s, vt, rhs, e->v.assign.value);
        if (!type_assignable(s, vt, rhs))
            sema_error(s, e->v.assign.value->line, e->v.assign.value->col, 1, "Type Mismatch", type_mismatch_detail(vt, rhs));
        check_implicit_conversion(s, vt, e->v.assign.value);
        e->type = vt;
        return e->type;
    }
    case EXPR_CHARACTERS:
        return e->type = type_array(TY_CHAR, e->character_prefix ? e->v.str_val.len : -1);
    case EXPR_ARRAY:
        return sema_array_literal(s, e, type_make(TY_UNKNOWN), false);
    case EXPR_DICT:
        if (sema_is_freestanding_core())
            sema_error(s, e->line, e->col, 1, "Freestanding Core", "Dictionary literals require freestanding gc runtime");
        return sema_dict_literal(s, e);
    case EXPR_CALL:
        return sema_call_expr(s, e);
    case EXPR_MEMBER_CALL:
    {
        Expr *recv = e->v.member_call.recv;
        // Parser recovery can produce member call nodes with missing member name.
        if (!e->v.member_call.name || !recv)
        {
            e->type = type_make(TY_UNKNOWN);
            return e->type;
        }
        int has_named_member = call_has_named_args(&e->v.member_call.arg_names);
        ParamList args = {0};
        args.count = e->v.member_call.args.count;
        args.cap = e->v.member_call.args.count;
        if (args.count > 0)
        {
            args.items = (Param *)kn_malloc(sizeof(Param) * (size_t)args.count);
            for (int i = 0; i < args.count; i++)
            {
                Type at = sema_expr(s, e->v.member_call.args.items[i]);
                args.items[i].type = at;
                args.items[i].name = "";
                args.items[i].src = s->src;
            }
        }
        int recv_rewritten_to_field = 0;

        // If receiver is a name, it could be a class or stdlib alias.
        if (recv && recv->kind == EXPR_VAR)
        {
            VarSym *v = resolve_value_name(s, recv);
            if (!v)
            {
                Type implicit_recv = type_make(TY_UNKNOWN);
                if (sema_try_current_class_field_expr(s, recv, &implicit_recv))
                {
                    if (recv->kind == EXPR_VAR)
                    {
                        e->type = implicit_recv;
                        return e->type;
                    }
                    recv_rewritten_to_field = 1;
                }
                if (!recv_rewritten_to_field)
                {
                    const KnStdFunc *std = resolve_std_by_alias(s, recv->v.var.name, e->v.member_call.name);
                    if (std)
                    {
                        if (e->v.member_call.type_args.count > 0)
                            sema_error(s, e->line, e->col, 1, "Invalid Generic Call", "Builtin function does not accept generic type arguments");
                        if (has_named_member)
                            sema_error(s, e->line, e->col, 1, "Invalid Named Argument", "Named arguments are not supported for this callable");
                        if (std->kind == KN_BUILTIN_IO_ASYNC_RUN)
                        {
                            if (e->v.member_call.args.count != 1)
                                sema_error_arg_count_named(s, e->line, e->col, 1, std->name, 1);
                            if (e->v.member_call.args.count == 1)
                            {
                                Type at = sema_expr(s, e->v.member_call.args.items[0]);
                                if (!is_async_task_type(at))
                                    sema_error(s, e->line, e->col, 1, "Async Run", "IO.Async.Run expects IO.Async.Task");
                                else if (e->v.member_call.args.items[0]->async_result_type.kind == TY_UNKNOWN)
                                    sema_error(s, e->line, e->col, 1, "Async Run", "Task result type is not known here");
                            }
                            e->v.member_call.builtin_id = (int)std->kind;
                            e->v.member_call.is_static = 1;
                            e->type = (e->v.member_call.args.count == 1)
                                ? e->v.member_call.args.items[0]->async_result_type
                                : type_make(TY_UNKNOWN);
                            check_call_safety(s, std->safety, e->line, e->col, 1);
                            return e->type;
                        }
                        if (std->kind == KN_BUILTIN_IO_ASYNC_SLEEP)
                        {
                            if (e->v.member_call.args.count != 1)
                                sema_error_arg_count_named(s, e->line, e->col, 1, std->name, 1);
                            if (e->v.member_call.args.count == 1)
                            {
                                Type at = sema_expr_with_expected(s, e->v.member_call.args.items[0], type_make(TY_INT), "Default literal requires parameter type");
                                if (!type_assignable(s, type_make(TY_INT), at))
                                    sema_error(s, e->v.member_call.args.items[0]->line, e->v.member_call.args.items[0]->col, 1, "Type Mismatch", type_mismatch_detail(type_make(TY_INT), at));
                            }
                            e->v.member_call.builtin_id = (int)std->kind;
                            e->v.member_call.is_static = 1;
                            check_call_safety(s, std->safety, e->line, e->col, 1);
                            return sema_mark_async_task_expr(e, type_make(TY_VOID));
                        }
                        if (std->kind == KN_BUILTIN_IO_ASYNC_YIELD)
                        {
                            if (e->v.member_call.args.count != 0)
                                sema_error_arg_count_named(s, e->line, e->col, 1, std->name, 0);
                            e->v.member_call.builtin_id = (int)std->kind;
                            e->v.member_call.is_static = 1;
                            check_call_safety(s, std->safety, e->line, e->col, 1);
                            return sema_mark_async_task_expr(e, type_make(TY_VOID));
                        }
                        Type conv_dst = type_make(TY_UNKNOWN);
                        int is_conv = builtin_conv_target(std->kind, &conv_dst);
                        int is_vararg = builtin_is_vararg(std->kind);
                        if (!is_vararg && e->v.member_call.args.count != std->param_count)
                            sema_error_arg_count_named(s, e->line, e->col, 1, std->name, std->param_count);
                        for (int i = 0; i < e->v.member_call.args.count; i++)
                        {
                            Expr *arg = e->v.member_call.args.items[i];
                            Type pt = is_vararg ? std->params[0] : std->params[i];
                            Type at = sema_builtin_arg_with_expected(s, arg, pt, "Default literal requires parameter type",
                                                                     std->kind, i);
                            if (is_conv && at.kind == TY_PTR && is_integer_kind(conv_dst.kind))
                                check_ptr_safety(s, arg->line, arg->col, 1, "Safe function cannot cast pointer to integer");
                            check_int_to_ptr_safety(s, pt, at, arg);
                            if (!type_assignable(s, pt, at))
                                sema_error(s, arg->line, arg->col, 1, "Type Mismatch", type_mismatch_detail(pt, at));
                            check_implicit_conversion(s, pt, arg);
                        }
                        e->v.member_call.builtin_id = (int)std->kind;
                        e->v.member_call.is_static = 1;
                        e->type = std->ret_type;
                        check_call_safety(s, std->safety, e->line, e->col, 1);
                        return e->type;
                    }

                    ClassDecl *c = find_visible_class(s, recv->v.var.name);
                    if (c)
                    {
                        specialize_method(s, e, c, &args);
                        if (e->v.member_call.type_args.count > 0)
                            sema_error(s, e->line, e->col, 1, "Invalid Generic Call", "No matching generic method");
                        ClassDecl *owner = 0;
                        int midx = -1;
                        int method_ambiguous = 0;
                        Method *m = find_method_hierarchy_call(s, c, e->v.member_call.name,
                                                               &e->v.member_call.args, &e->v.member_call.arg_names,
                                                               &args, 1, &owner, &midx, &method_ambiguous);
                        if (method_ambiguous)
                            sema_error(s, e->line, e->col, 1, "Ambiguous Method", "Multiple overloaded methods match this call");
                        if (!m)
                        {
                            sema_error(s, e->line, e->col, 1, "Unknown Method", "Static method not found");
                            e->type = type_make(TY_UNKNOWN);
                            return e->type;
                        }
                        else
                        {
                            const char **param_names = alloc_param_names_from_paramlist(&m->params);
                            (void)prepare_call_args(s, e->line, e->col, &e->v.member_call.args, &e->v.member_call.arg_names,
                                                    &args, m->is_variadic, m->params.items, m->params.count,
                                                    param_names, m->name, 1, 1);
                            retype_prepared_args(s, &e->v.member_call.args, &args, m->params.items, m->params.count,
                                                 "Default literal requires parameter type");
                            if (param_names) kn_free((void *)param_names);
                        }
                        check_access(s, owner, m->access, e->line, e->col);
                        check_call_safety(s, m->safety, e->line, e->col, 1);
                        e->v.member_call.is_static = 1;
                        e->v.member_call.static_type = class_qname(c);
                        e->v.member_call.method_index = midx;
                        e->v.member_call.method_owner = owner ? class_qname(owner) : class_qname(c);
                        if (m->is_async)
                            return sema_mark_async_task_expr(e, m->async_result_type);
                        e->type = m->ret_type;
                        return e->type;
                    }
                }
            }
            else
            {
                v->used = 1;
            }
        }

        // Qualified call like App.Test.Test()
        if (!recv_rewritten_to_field)
        {
            const char *qname = build_qualified_call_name(s, recv, e->v.member_call.name);
            if (qname)
            {
                int known_accessible_source_module = 0;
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
                        if (qc)
                        {
                            fname = specialize_method(s, e, qc, &args);
                            if (e->v.member_call.type_args.count > 0)
                                sema_error(s, e->line, e->col, 1, "Invalid Generic Call", "No matching generic method");
                            ClassDecl *owner = 0;
                            int midx = -1;
                            int method_ambiguous = 0;
                            Method *m = find_method_hierarchy_call(s, qc, fname,
                                                                   &e->v.member_call.args, &e->v.member_call.arg_names,
                                                                   &args, 1, &owner, &midx, &method_ambiguous);
                            if (method_ambiguous)
                                sema_error(s, e->line, e->col, 1, "Ambiguous Method", "Multiple overloaded methods match this call");
                            if (m)
                            {
                                const char **param_names = alloc_param_names_from_paramlist(&m->params);
                                (void)prepare_call_args(s, e->line, e->col, &e->v.member_call.args, &e->v.member_call.arg_names,
                                                        &args, m->is_variadic, m->params.items, m->params.count,
                                                        param_names, m->name, 1, 1);
                                retype_prepared_args(s, &e->v.member_call.args, &args, m->params.items, m->params.count,
                                                     "Default literal requires parameter type");
                                if (param_names) kn_free((void *)param_names);

                                check_access(s, owner, m->access, e->line, e->col);
                                check_call_safety(s, m->safety, e->line, e->col, 1);
                                e->v.member_call.is_static = 1;
                                e->v.member_call.static_type = class_qname(qc);
                                e->v.member_call.method_index = midx;
                                e->v.member_call.method_owner = owner ? class_qname(owner) : class_qname(qc);
                                if (m->is_async)
                                    return sema_mark_async_task_expr(e, m->async_result_type);
                                e->type = m->ret_type;
                                return e->type;
                            }
                        }

                        const char *std_mod = qc ? class_qname(qc) : mod;
                        known_accessible_source_module =
                            !kn_std_module_has(std_mod) &&
                            sema_knows_standard_module(s, std_mod) &&
                            (module_accessible_by_namespace(s, std_mod) ||
                             std_module_accessible(s, std_mod, fname));
                        if (sema_knows_standard_module(s, std_mod) &&
                            !module_accessible_by_namespace(s, std_mod) &&
                            !std_module_accessible(s, std_mod, fname))
                        {
                            sema_error(s, e->line, e->col, 1, "Missing Get", "Standard module not imported; add a Get statement");
                            e->type = type_make(TY_UNKNOWN);
                            return e->type;
                        }

                        const KnStdFunc *stdq = 0;
                        if (kn_std_module_has(std_mod))
                        {
                            const char *resolved = resolve_std_symbol_in_module(s, std_mod, fname);
                            stdq = kn_std_find(std_mod, resolved);
                            if (!stdq && std_module_accessible(s, std_mod, fname))
                                sema_error(s, e->line, e->col, 1, "Unknown Symbol", "Symbol not found in module");
                        }
                        else
                        {
                            stdq = resolve_std_by_module_member(s, std_mod, fname);
                        }
                        if (stdq)
                        {
                            if (e->v.member_call.type_args.count > 0)
                                sema_error(s, e->line, e->col, 1, "Invalid Generic Call", "Builtin function does not accept generic type arguments");
                            if (has_named_member)
                                sema_error(s, e->line, e->col, 1, "Invalid Named Argument", "Named arguments are not supported for this callable");
                            if (stdq->kind == KN_BUILTIN_IO_ASYNC_RUN)
                            {
                                if (e->v.member_call.args.count != 1)
                                    sema_error_arg_count_named(s, e->line, e->col, 1, stdq->name, 1);
                                if (e->v.member_call.args.count == 1)
                                {
                                    Type at = sema_expr(s, e->v.member_call.args.items[0]);
                                    if (!is_async_task_type(at))
                                        sema_error(s, e->line, e->col, 1, "Async Run", "IO.Async.Run expects IO.Async.Task");
                                    else if (e->v.member_call.args.items[0]->async_result_type.kind == TY_UNKNOWN)
                                        sema_error(s, e->line, e->col, 1, "Async Run", "Task result type is not known here");
                                }
                                e->v.member_call.builtin_id = (int)stdq->kind;
                                e->v.member_call.is_static = 1;
                                e->type = (e->v.member_call.args.count == 1)
                                    ? e->v.member_call.args.items[0]->async_result_type
                                    : type_make(TY_UNKNOWN);
                                check_call_safety(s, stdq->safety, e->line, e->col, 1);
                                return e->type;
                            }
                            if (stdq->kind == KN_BUILTIN_IO_ASYNC_SLEEP)
                            {
                                if (e->v.member_call.args.count != 1)
                                    sema_error_arg_count_named(s, e->line, e->col, 1, stdq->name, 1);
                                if (e->v.member_call.args.count == 1)
                                {
                                    Type at = sema_expr_with_expected(s, e->v.member_call.args.items[0], type_make(TY_INT), "Default literal requires parameter type");
                                    if (!type_assignable(s, type_make(TY_INT), at))
                                        sema_error(s, e->v.member_call.args.items[0]->line, e->v.member_call.args.items[0]->col, 1, "Type Mismatch", type_mismatch_detail(type_make(TY_INT), at));
                                }
                                e->v.member_call.builtin_id = (int)stdq->kind;
                                e->v.member_call.is_static = 1;
                                check_call_safety(s, stdq->safety, e->line, e->col, 1);
                                return sema_mark_async_task_expr(e, type_make(TY_VOID));
                            }
                            if (stdq->kind == KN_BUILTIN_IO_ASYNC_YIELD)
                            {
                                if (e->v.member_call.args.count != 0)
                                    sema_error_arg_count_named(s, e->line, e->col, 1, stdq->name, 0);
                                e->v.member_call.builtin_id = (int)stdq->kind;
                                e->v.member_call.is_static = 1;
                                check_call_safety(s, stdq->safety, e->line, e->col, 1);
                                return sema_mark_async_task_expr(e, type_make(TY_VOID));
                            }
                            Type conv_dst = type_make(TY_UNKNOWN);
                            int is_conv = builtin_conv_target(stdq->kind, &conv_dst);
                            int is_vararg = builtin_is_vararg(stdq->kind);
                            if (!is_vararg && e->v.member_call.args.count != stdq->param_count)
                                sema_error_arg_count_named(s, e->line, e->col, 1, stdq->name, stdq->param_count);
                            for (int i = 0; i < e->v.member_call.args.count; i++)
                            {
                                Expr *arg = e->v.member_call.args.items[i];
                                Type pt = is_vararg ? stdq->params[0] : stdq->params[i];
                                Type at = sema_builtin_arg_with_expected(s, arg, pt, "Default literal requires parameter type",
                                                                         stdq->kind, i);
                                if (is_conv && at.kind == TY_PTR && is_integer_kind(conv_dst.kind))
                                    check_ptr_safety(s, arg->line, arg->col, 1, "Safe function cannot cast pointer to integer");
                                check_int_to_ptr_safety(s, pt, at, arg);
                                if (!type_assignable(s, pt, at))
                                    sema_error(s, arg->line, arg->col, 1, "Type Mismatch", type_mismatch_detail(pt, at));
                                check_implicit_conversion(s, pt, arg);
                            }
                            e->v.member_call.builtin_id = (int)stdq->kind;
                            e->v.member_call.is_static = 1;
                            e->type = stdq->ret_type;
                            check_call_safety(s, stdq->safety, e->line, e->col, 1);
                            return e->type;
                        }
                        if (qc)
                        {
                            sema_error(s, e->line, e->col, 1, "Unknown Method", "Static method not found");
                            e->type = type_make(TY_UNKNOWN);
                            return e->type;
                        }
                    }
                }

                if (kn_template_revision(s->metas->templates) >= 0)
                {
                    const char *member = 0;
                    const char *unit = split_qualified_owner_member(expand_alias_qualified_name(s,qname), &member);
                    if (unit && member)
                    {
                        const char *symbol = specialize_call(s,e,unit,0,member,&args,
                                &e->v.member_call.arg_names,&e->v.member_call.type_args);
                        if (symbol)
                        {
                            const char *original = split_qualified_owner_member(qname, 0);
                            qname = join_qualified_name(original, symbol);
                        }
                    }
                }
                int ambiguous_call = 0;
                Func *qfn = functable_find_visible_qualified_call(&s->funcs, s, qname,
                        &e->v.member_call.args, &e->v.member_call.arg_names, &args,
                        &e->v.member_call.type_args, &ambiguous_call);
                if (ambiguous_call)
                {
                    sema_error(s, e->line, e->col, 1, "Ambiguous Call", "Multiple overloaded functions match this call");
                    return e->type = type_make(TY_UNKNOWN);
                }
                if (!qfn)
                {
                    Func *single = functable_find_visible_qualified(&s->funcs, s, qname);
                    if (single && !single->is_overload) qfn = single;
                }
                if (qfn)
                {
                    if (func_is_generic_template(qfn))
                    {
                        int explicit_count = e->v.member_call.type_args.count;
                        Type *type_args = explicit_count
                            ? copy_and_validate_type_args(s, &e->v.member_call.type_args, e->line, e->col)
                            : infer_call_types(s, qfn, &e->v.member_call.args, &args, &e->v.member_call.arg_names, e->line, e->col);
                        if (!type_args) return e->type = type_make(TY_UNKNOWN);
                        Func *inst = instantiate_generic_func(s, qfn, type_args,
                            explicit_count ? explicit_count : qfn->type_param_count, e->line, e->col);
                        if (!inst)
                        {
                            e->type = type_make(TY_UNKNOWN);
                            return e->type;
                        }
                        qfn = functable_find(&s->funcs, inst->qname ? inst->qname : inst->name);
                        if (!qfn)
                        {
                            sema_error(s, e->line, e->col, 1, "Generic Function", "Failed to resolve instantiated generic function");
                            e->type = type_make(TY_UNKNOWN);
                            return e->type;
                        }
                    }
                    else if (e->v.member_call.type_args.count > 0)
                    {
                        sema_error(s, e->line, e->col, 1, "Invalid Generic Call", "Type arguments can only be used with generic functions");
                    }

                    {
                        const char **param_names = alloc_param_names_from_paramlist(&qfn->params);
                        (void)prepare_call_args(s, e->line, e->col, &e->v.member_call.args, &e->v.member_call.arg_names,
                                                &args, qfn->is_variadic,
                                                qfn->params.items, qfn->params.count,
                                                param_names, qfn->name, 1, 1);
                        retype_prepared_args(s, &e->v.member_call.args, &args, qfn->params.items, qfn->params.count,
                                             "Default literal requires parameter type");
                        if (param_names) kn_free((void *)param_names);
                    }

                    for (int i = 0; i < qfn->params.count; i++)
                    {
                        Expr *arg = e->v.member_call.args.items[i];
                        Type pt = qfn->params.items[i].type;
                        Type at = args.items[i].type;
                        check_int_to_ptr_safety(s, pt, at, arg);
                        if (!type_assignable(s, pt, at))
                            sema_error(s, arg->line, arg->col, 1, "Type Mismatch", type_mismatch_detail(pt, at));
                        check_implicit_conversion(s, pt, arg);
                    }
                    check_call_safety(s, qfn->safety, e->line, e->col, 1);
                    e->v.member_call.is_qual_call = 1;
                    e->v.member_call.qual_name = qfn && qfn->qname ? qfn->qname : qname;
                    e->type = qfn->ret_type;
                    return e->type;
                }
                {
                    Func *hidden = functable_find(&s->funcs, qname);
                    if (hidden && hidden->unit && import_has_alias_for_module(s, hidden->unit))
                    {
                        sema_error(s, e->line, e->col, 1, "Scoped Symbol Required", "Imported module function must be called with module or alias qualifier");
                        e->type = type_make(TY_UNKNOWN);
                        return e->type;
                    }
                }
                if (known_accessible_source_module)
                {
                    sema_error(s, e->line, e->col, 1, "Unknown Symbol", "Symbol not found in module");
                    e->type = type_make(TY_UNKNOWN);
                    return e->type;
                }
            }
        }

        Type rt = type_make(TY_UNKNOWN);
        if (recv)
        {
            if (recv->kind == EXPR_VAR)
            {
                Type implicit_recv = type_make(TY_UNKNOWN);
                if (!scope_find(s->scope, recv->v.var.name) &&
                    sema_try_current_class_field_expr(s, recv, &implicit_recv))
                {
                    if (recv->kind == EXPR_VAR)
                    {
                        e->type = implicit_recv;
                        return e->type;
                    }
                }
            }
            if (recv->kind == EXPR_VAR)
            {
                VarSym *v = resolve_value_name(s, recv);
                if (!v)
                {
                    sema_error(s, recv->line, recv->col, 1, "Unknown Variable", "Variable not defined");
                    e->type = type_make(TY_UNKNOWN);
                    return e->type;
                }
                rt = recv->type = v->type;
                recv->borrow_bytes = !e->addressed && (!kn_strcmp(e->v.member_call.name, "Length") ||
                    !kn_strcmp(e->v.member_call.name, "Index"));
                fold_text(s, recv);
            }
            else
            {
                rt = e->v.member_call.bound_index_receiver ? recv->type : sema_expr(s, recv);
            }
        }

        if (rt.kind == TY_CLASS)
        {
            ClassDecl *owner = NULL;
            ClassDecl *cls = find_class(s, rt.name);
            int index = -1;
            Field *field = cls ? find_field_hierarchy(s, cls, e->v.member_call.name, &owner, &index) : NULL;
            if (field && field->type.callable == 1 && !field->is_static)
            {
                check_access(s, owner, field->access, e->line, e->col);
                Expr *callee = new_expr(EXPR_MEMBER, e->line, e->col);
                callee->v.member.recv = recv;
                callee->v.member.name = e->v.member_call.name;
                callee->v.member.field_index = index;
                callee->v.member.field_owner = owner ? class_qname(owner) : class_qname(cls);
                callee->type = field->type;
                ExprList values = e->v.member_call.args;
                NameList names = e->v.member_call.arg_names;
                e->kind = EXPR_INVOKE;
                e->v.invoke.callee = callee;
                e->v.invoke.args = values;
                e->v.invoke.arg_names = names;
                return sema_typed_invoke(s, e, field->type);
            }
        }
        if (rt.kind == TY_CLASS && kn_template_revision(s->metas->templates) >= 0)
        {
            ClassDecl *receiver_class = find_class(s, rt.name);
            if (receiver_class) specialize_method(s, e, receiver_class, &args);
            else
            {
                InterfaceDecl *iface = find_interface(s, rt.name);
                if (iface)
                {
                    const char *symbol = specialize_call(s,e,iface->unit,iface->name,e->v.member_call.name,
                        &args,&e->v.member_call.arg_names,&e->v.member_call.type_args);
                    if (symbol) e->v.member_call.name = symbol;
                }
            }
        }
        if (e->v.member_call.type_args.count > 0)
            sema_error(s, e->line, e->col, 1, "Invalid Generic Call", "Type arguments are only valid for generic function calls");
        if (sema_try_member_block_builtin(s, e, &rt, &args))
            return e->type;

        if (has_named_member && (rt.kind!=TY_CLASS ||
            (!find_class(s,rt.name) && !find_interface(s,rt.name))))
            sema_error(s, e->line, e->col, 1, "Invalid Named Argument", "Named arguments are not supported for this callable");

        if (sema_try_member_common_builtin(s, e, &rt))
            return e->type;

        if (sema_try_member_any_builtin(s, e, &rt))
            return e->type;

        if (sema_try_member_string_array_builtin(s, e, &rt, &args))
            return e->type;

        if (sema_try_member_dict_builtin(s, e, &rt, &args))
            return e->type;

        if (sema_try_member_list_builtin(s, e, &rt, &args))
            return e->type;

        if (sema_try_member_set_builtin(s, e, &rt, &args))
            return e->type;

        if (rt.kind != TY_CLASS)
        {
            sema_error(s, e->line, e->col, 1, "Invalid Member", "Member call requires class instance");
            e->type = type_make(TY_UNKNOWN);
            return e->type;
        }
        ClassDecl *c = find_class(s, rt.name);
        if (!c)
        {
            InterfaceDecl *iface = find_interface(s, rt.name);
            if (iface)
            {
                int midx = -1;
                CallCandidate *set = 0;
                int ambiguous = 0;
                for (int i = 0; i < iface->methods.count; i++)
                {
                    Method *m = &iface->methods.items[i];
                    if (kn_strcmp(m->name, e->v.member_call.name) != 0) continue;
                    if (call_args_match_params(s, e->line, e->col, &e->v.member_call.args,
                                               &e->v.member_call.arg_names, &args, &m->params, m->is_variadic))
                    {
                        add_call_candidate(s, &set, m, 0, i, 0, &e->v.member_call.args,
                                           &e->v.member_call.arg_names, &args, &m->params, m->is_variadic, 0);
                    }
                }
                Method *im = (Method *)select_call_candidate(set, args.count, 0, &midx, &ambiguous);
                if (ambiguous)
                {
                    sema_error(s, e->line, e->col, 1, "Ambiguous Method", "Multiple overloaded methods match this call");
                    e->type = type_make(TY_UNKNOWN);
                    return e->type;
                }
                if (!im)
                {
                    sema_error(s, e->line, e->col, 1, "Unknown Method", "Interface method not found");
                    e->type = type_make(TY_UNKNOWN);
                    return e->type;
                }
                {
                    const char **param_names = alloc_param_names_from_paramlist(&im->params);
                    (void)prepare_call_args(s, e->line, e->col, &e->v.member_call.args, &e->v.member_call.arg_names,
                                            &args, im->is_variadic, im->params.items, im->params.count,
                                            param_names, im->name, 1, 1);
                    retype_prepared_args(s, &e->v.member_call.args, &args, im->params.items, im->params.count,
                                         "Default literal requires parameter type");
                    if (param_names) kn_free((void *)param_names);
                }
                check_call_safety(s, im->safety, e->line, e->col, 1);
                e->v.member_call.is_static = 0;
                e->v.member_call.method_index = midx;
                e->v.member_call.method_owner = interface_qname(iface);
                if (im->is_async)
                    return sema_mark_async_task_expr(e, im->async_result_type);
                e->type = im->ret_type;
                return e->type;
            }
            sema_error(s, e->line, e->col, 1, "Unknown Type", "Class not found");
            e->type = type_make(TY_UNKNOWN);
            return e->type;
        }
        ClassDecl *owner = 0;
        int midx = -1;
        int method_ambiguous = 0;
        Method *m = find_method_hierarchy_call(s, c, e->v.member_call.name,
                                               &e->v.member_call.args, &e->v.member_call.arg_names,
                                               &args, 0, &owner, &midx, &method_ambiguous);
        if (method_ambiguous)
            sema_error(s, e->line, e->col, 1, "Ambiguous Method", "Multiple overloaded methods match this call");
        if (!m)
        {
            // A unique same-arity method gives a better diagnostic than "not found".
            Method *shape = find_method_named_arity_hierarchy(s, c, e->v.member_call.name,
                                                             args.count, 0, 0, 0);
            if (shape && !shape->is_overload && !method_ambiguous)
            {
                for (int i = 0; i < args.count; ++i)
                {
                    int j = i;
                    const NameList *names = &e->v.member_call.arg_names;
                    if (i < names->count && names->items[i] && names->items[i][0])
                    {
                        for (j = 0; j < shape->params.count; ++j)
                            if (!kn_strcmp(names->items[i], shape->params.items[j].name)) break;
                        if (j == shape->params.count) continue;
                    }
                    Type expected = shape->params.items[j].type;
                    Expr *arg = e->v.member_call.args.items[i];
                    if (arg && !call_arg_matches_param(s, arg, args.items[i].type, expected))
                    {
                        sema_error(s, arg->line, arg->col, 1, "Type Mismatch",
                                   type_mismatch_detail(expected, args.items[i].type));
                        return e->type = type_make(TY_UNKNOWN);
                    }
                }
            }
            sema_error(s, e->line, e->col, 1, "Unknown Method", "Method not found");
            e->type = type_make(TY_UNKNOWN);
            return e->type;
        }
        {
            const char **param_names = alloc_param_names_from_paramlist(&m->params);
            (void)prepare_call_args(s, e->line, e->col, &e->v.member_call.args, &e->v.member_call.arg_names,
                                    &args, m->is_variadic, m->params.items, m->params.count,
                                    param_names, m->name, 1, 1);
            retype_prepared_args(s, &e->v.member_call.args, &args, m->params.items, m->params.count,
                                 "Default literal requires parameter type");
            if (param_names) kn_free((void *)param_names);
        }
        if (m->is_static)
            sema_error(s, e->line, e->col, 1, "Invalid Call", "Static method requires class name");
        check_access(s, owner, m->access, e->line, e->col);
        check_call_safety(s, m->safety, e->line, e->col, 1);
        e->v.member_call.is_static = 0;
        e->v.member_call.method_index = midx;
        e->v.member_call.method_owner = owner ? class_qname(owner) : class_qname(c);
        if (m->is_async)
            return sema_mark_async_task_expr(e, m->async_result_type);
        e->type = m->ret_type;
        return e->type;
    }
    case EXPR_BINARY:
        return sema_binary_expr(s, e);
    case EXPR_IF:
        return sema_if_expr(s, e);
    case EXPR_SWITCH:
        return sema_switch_expr(s, e);
    case EXPR_IS:
        return sema_is_expr(s, e);
    case EXPR_UNARY:
        return sema_unary_expr(s, e);
    case EXPR_INDEX:
        return sema_index_expr(s, e, NULL);
    case EXPR_CAST:
        return sema_cast_expr(s, e);
    default: break;
    }
    sema_error(s, e->line, e->col, 1, "Unknown Expression", "Unsupported expression");
    return type_make(TY_UNKNOWN);
}
