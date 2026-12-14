// Definite assignment and nullable reference checks run after ordinary binding.
// Keep the facts local to the body. A declaration shadows earlier bindings,
// and only continuing alternatives participate in the join.
typedef struct
{
    const char *name;
    Field *field;
    int assigned;
    int present;
    int nullable;
    int captured;
} KnNullFact;

typedef struct KnNullPath
{
    Sema *sema;
    KnNullFact *facts;
    int count, capacity;
    int exited;
    Expr *guard, *capture_site;
    int outer_count;
    struct KnNullPath *breaks, *continues;
} KnNullPath;

static int null_enabled(Sema *s, const char *unit)
{
    return s->strict_null && !sema_knows_standard_module(s, unit) && !s->saw_stmt_depth_limit &&
        !s->saw_expr_depth_limit && !kn_diag_error_count();
}

static int null_required(Type type)
{
    return !type.nullable && is_nullable_reference(type);
}

static int null_literal(Expr *e)
{
    return e && (e->kind == EXPR_NULL || e->kind == EXPR_DEFAULT);
}

static void null_declare(KnNullPath *path, const char *name, Field *field, int assigned, int present, int nullable)
{
    if (path->count == path->capacity)
    {
        path->capacity = path->capacity ? 2 * path->capacity : 8;
        path->facts = (KnNullFact *)kn_realloc(path->facts, (size_t)path->capacity * sizeof(KnNullFact));
    }
    path->facts[path->count++] = (KnNullFact){name, field, assigned, present, nullable, 0};
}

static KnNullPath null_fork(KnNullPath *path)
{
    KnNullPath copy = *path;
    copy.capacity = copy.count;
    if (copy.count)
    {
        size_t size = (size_t)copy.count * sizeof(KnNullFact);
        copy.facts = (KnNullFact *)kn_malloc(size);
        kn_memcpy(copy.facts, path->facts, size);
    }
    else copy.facts = NULL;
    return copy;
}

static int null_join(KnNullPath *path, KnNullPath *a, KnNullPath *b)
{
    int changed = path->exited != (a->exited && b->exited);
    for (int i = 0; i < path->count; ++i)
    {
        KnNullFact *fact = path->facts + i;
        KnNullFact previous = *fact;
        fact->assigned = (a->exited || a->facts[i].assigned) && (b->exited || b->facts[i].assigned);
        fact->present = (a->exited || a->facts[i].present) && (b->exited || b->facts[i].present);
        fact->captured = a->facts[i].captured || b->facts[i].captured;
        if (fact->assigned != previous.assigned || fact->present != previous.present ||
            fact->captured != previous.captured) changed = 1;
    }
    path->exited = a->exited && b->exited;
    return changed;
}

static KnNullFact *null_find(KnNullPath *path, const char *name, int field)
{
    if (!name) return NULL;
    for (int i = path->count - 1; i >= 0; --i)
        if (!!path->facts[i].field == field && !kn_strcmp(path->facts[i].name, name))
        {
            if (i < path->outer_count)
            {
                KnNullFact *fact = path->facts + i;
                fact->captured = 1;
                if (!field && !fact->assigned && path->capture_site)
                {
                    Expr *site = path->capture_site;
                    sema_error(path->sema, site->line, site->col, 1, "Uninitialized Reference",
                               "A reference must be initialized before use");
                    fact->assigned = fact->present = 1;
                }
            }
            return path->facts + i;
        }
    return NULL;
}

static KnNullFact *null_binding(KnNullPath *path, Expr *expr)
{
    if (expr && expr->kind == EXPR_VAR && !expr->unit_global)
        return null_find(path, expr->v.var.name, 0);
    if (expr && expr->kind == EXPR_MEMBER && expr->v.member.recv &&
        expr->v.member.recv->kind == EXPR_THIS)
        return null_find(path, expr->v.member.name, 1);
    return NULL;
}

static void null_refine(KnNullPath *path, Expr *test, int truth)
{
    if (!test) return;
    if (test->kind == EXPR_UNARY && test->v.unary.op == TOK_NOT)
    {
        null_refine(path, test->v.unary.expr, !truth);
        return;
    }
    if (test->kind != EXPR_BINARY) return;
    int op = test->v.binary.op;
    Expr *a = test->v.binary.left, *b = test->v.binary.right;
    if ((op == TOK_ANDAND && truth) || (op == TOK_OROR && !truth))
    {
        null_refine(path, a, truth);
        null_refine(path, b, truth);
    }
    if (op != TOK_EQ && op != TOK_NE) return;
    KnNullFact *fact = null_binding(path, null_literal(a) ? b : null_literal(b) ? a : NULL);
    if (fact && fact->assigned) fact->present = truth == (op == TOK_NE);
}

static int null_visit(KnNullPath *path, Expr *e, int require);
static void null_statement(KnNullPath *path, Stmt *st);

static void null_arguments(KnNullPath *path, ExprList *args)
{
    for (int i = 0; i < args->count; ++i)
        null_visit(path, args->items[kn_argument_slot(args, i)], 0);
}

static int null_evaluate(KnNullPath *path, Expr *e)
{
    KnNullFact *fact = null_binding(path, e);
    if (fact)
    {
        if (!fact->assigned)
        {
            sema_error(path->sema, e->line, e->col, 1, "Uninitialized Reference",
                "A reference must be initialized before use");
            return 1;
        }
        return fact->present;
    }
    switch (e->kind)
    {
    case EXPR_NULL:
    case EXPR_DEFAULT:
        return 0;
    case EXPR_ASSIGN:
    {
        Expr *left = e->v.assign.target;
        KnNullFact *target = null_binding(path, left);
        if (!target) null_visit(path, left, 0);
        int present = null_visit(path, e->v.assign.value, null_required(e->type));
        if (target)
        {
            target->assigned = 1;
            target->present = present;
        }
        return present;
    }
    case EXPR_IF:
    {
        int known = null_visit(path, e->v.if_expr.cond, 0);
        KnNullPath yes = null_fork(path), no = null_fork(path);
        if (e->coalesce) yes.guard = e->v.if_expr.cond;
        else
        {
            null_refine(&yes, e->v.if_expr.cond, 1);
            null_refine(&no, e->v.if_expr.cond, 0);
        }
        int a = null_visit(&yes, e->v.if_expr.then_expr, 0);
        int b = null_visit(&no, e->v.if_expr.else_expr, 0);
        if (e->coalesce && known) no.exited = 1;
        null_join(path, &yes, &no);
        kn_free(yes.facts);
        kn_free(no.facts);
        return a && (b || no.exited);
    }
    case EXPR_SWITCH:
    {
        null_visit(path, e->v.switch_expr.value, 0);
        int present = 1;
        for (int i = 0; i < e->v.switch_expr.cases.count; ++i)
        {
            ExprSwitchCase *arm = e->v.switch_expr.cases.items + i;
            KnNullPath branch = null_fork(path);
            null_visit(&branch, arm->match, 0);
            present &= null_visit(&branch, arm->body, 0);
            null_join(path, path, &branch);
            kn_free(branch.facts);
        }
        return present;
    }
    case EXPR_BINARY:
        null_visit(path, e->v.binary.left, 0);
        if (e->v.binary.op == TOK_ANDAND || e->v.binary.op == TOK_OROR)
        {
            KnNullPath branch = null_fork(path);
            null_refine(&branch, e->v.binary.left, e->v.binary.op == TOK_ANDAND);
            null_visit(&branch, e->v.binary.right, 0);
            null_join(path, path, &branch);
            kn_free(branch.facts);
        }
        else null_visit(path, e->v.binary.right, 0);
        break;
    case EXPR_MEMBER:
        if (!e->v.member.is_static) null_visit(path, e->v.member.recv, 1);
        break;
    case EXPR_MEMBER_CALL:
        if (!e->v.member_call.is_static && !e->v.member_call.is_qual_call)
            null_visit(path, e->v.member_call.recv, 1);
        null_arguments(path, &e->v.member_call.args);
        break;
    case EXPR_INVOKE:
        null_visit(path, e->v.invoke.callee, 1);
        null_arguments(path, &e->v.invoke.args);
        break;
    case EXPR_CALL: null_arguments(path, &e->v.call.args); break;
    case EXPR_NEW: null_arguments(path, &e->v.new_expr.args); break;
    case EXPR_INDEX:
        null_visit(path, e->v.index.recv, 1);
        null_visit(path, e->v.index.index, 0);
        break;
    case EXPR_ARRAY: null_arguments(path, &e->v.array.items); break;
    case EXPR_PACKAGE: null_arguments(path, &e->v.package.items); break;
    case EXPR_DICT:
        null_arguments(path, &e->v.dict.keys);
        null_arguments(path, &e->v.dict.values);
        break;
    case EXPR_CAST:
        return null_visit(path, e->v.cast.expr, null_required(e->type));
    case EXPR_UNARY: null_visit(path, e->v.unary.expr, 0); break;
    case EXPR_IS: null_visit(path, e->v.is_expr.expr, 0); break;
    case EXPR_AWAIT: null_visit(path, e->v.await_expr.expr, 1); break;
    case EXPR_ANON_FUNC:
    case EXPR_BLOCK_LITERAL:
    {
        KnNullPath body = null_fork(path);
        body.guard = NULL;
        body.breaks = body.continues = NULL;
        body.outer_count = body.count;
        body.capture_site = e;
        for (int i = 0; i < body.count; ++i)
        {
            if (body.facts[i].nullable) body.facts[i].present = 0;
        }
        if (e->kind == EXPR_ANON_FUNC)
        {
            for (int i = 0; i < e->v.anon_func.param_count; ++i)
            {
                Param *param = e->v.anon_func.params + i;
                null_declare(&body, param->name, NULL, 1, !param->type.nullable, param->type.nullable);
            }
            null_statement(&body, e->v.anon_func.body);
        }
        else null_statement(&body, e->v.block_lit.body);
        for (int i = 0; i < path->count; ++i)
            if (body.facts[i].captured) path->facts[i].captured = 1;
        kn_free(body.facts);
        break;
    }
    default: break;
    }
    if (e->kind == EXPR_CALL || e->kind == EXPR_MEMBER_CALL || e->kind == EXPR_INVOKE || e->kind == EXPR_NEW)
        for (int i = 0; i < path->count; ++i)
            if (path->facts[i].captured && path->facts[i].nullable) path->facts[i].present = 0;
    return !e->type.nullable && e->type.kind != TY_NULL;
}

static int null_visit(KnNullPath *path, Expr *e, int require)
{
    if (!e || e == path->guard) return 1;
    int present = null_evaluate(path, e);
    if (!present && (require || e->requires_non_null))
        sema_error(path->sema, e->line, e->col, 1, "Possible Null", "A non-null reference is required");
    return present;
}

static void null_exit(KnNullPath *path)
{
    for (int i = 0; i < path->count; ++i)
    {
        Field *field = path->facts[i].field;
        if (i >= path->outer_count && field && !path->facts[i].assigned)
            sema_error(path->sema, field->name_line, field->name_col, 1, "Uninitialized Reference",
                sema_detail("Constructor does not initialize ", field->name, "", ""));
    }
}

static void null_storage(Sema *s, Type type, Expr *init, int line, int col)
{
    Type leaf = type;
    while (leaf.kind == TY_ARRAY && leaf.array_len > 0) leaf = type_immediate_elem(leaf);
    if (type.kind != TY_ARRAY || !null_required(leaf)) return;
    if (init && !null_literal(init))
    {
        if (init->kind != EXPR_ARRAY) return;
        Type element = type_immediate_elem(type);
        for (int i = 0; i < init->v.array.items.count; ++i)
            null_storage(s, element, init->v.array.items.items[i], line, col);
        if (init->v.array.items.count == type.array_len) return;
    }
    sema_error(s, line, col, 1, "Uninitialized Reference",
        "Initialize every non-null array element or use nullable elements");
}

static void null_statement(KnNullPath *path, Stmt *st)
{
    if (!st || path->exited) return;
    switch (st->kind)
    {
    case ST_BLOCK:
    {
        int before = path->count;
        for (int i = 0; i < st->v.block.stmts.count && !path->exited; ++i)
            null_statement(path, st->v.block.stmts.items[i]);
        path->count = before;
        break;
    }
    case ST_VAR:
    {
        Type type = st->v.var.type;
        Expr *init = st->v.var.init;
        int present = null_visit(path, init, null_required(type));
        null_storage(path->sema, type, init, st->line, st->col);
        null_declare(path, st->v.var.name, NULL, init || !null_required(type),
            init ? present : !type.nullable, type.nullable);
        break;
    }
    case ST_ASSIGN:
    {
        KnNullFact *target = null_find(path, st->v.assign.name, 0);
        int present = null_visit(path, st->v.assign.value, 0);
        if (target)
        {
            target->assigned = 1;
            target->present = present;
        }
        break;
    }
    case ST_EXPR: null_visit(path, st->v.expr.expr, 0); break;
    case ST_IF:
    case ST_TRY:
    {
        Expr *test = st->kind == ST_IF ? st->v.ifs.cond : NULL;
        null_visit(path, test, 0);
        KnNullPath yes = null_fork(path), no = null_fork(path);
        null_refine(&yes, test, 1);
        null_refine(&no, test, 0);
        if (test && st->v.ifs.is_const)
        {
            yes.exited = !st->v.ifs.const_value;
            no.exited = st->v.ifs.const_value;
        }
        null_statement(&yes, test ? st->v.ifs.then_s : st->v.trys.try_block);
        null_statement(&no, test ? st->v.ifs.else_s : st->v.trys.catch_block);
        null_join(path, &yes, &no);
        kn_free(yes.facts);
        kn_free(no.facts);
        break;
    }
    case ST_SWITCH:
    {
        null_visit(path, st->v.switchs.value, 0);
        KnNullPath after = null_fork(path);
        after.exited = 1;
        int exhaustive = 0;
        for (int i = 0; i < st->v.switchs.cases.count; ++i)
        {
            StmtSwitchCase *arm = st->v.switchs.cases.items + i;
            KnNullPath branch = null_fork(path);
            exhaustive |= arm->is_default;
            null_visit(&branch, arm->match, 0);
            null_statement(&branch, arm->body);
            null_join(&after, &after, &branch);
            kn_free(branch.facts);
        }
        null_join(path, &after, exhaustive ? &after : path);
        kn_free(after.facts);
        break;
    }
    case ST_FOR:
    case ST_WHILE:
    {
        int before = path->count;
        int is_for = st->kind == ST_FOR;
        if (is_for) null_statement(path, st->v.fors.init);
        Expr *condition = is_for ? st->v.fors.cond : st->v.whiles.cond;
        // The loop can be entered from its initializer or from any back edge.
        for (;;)
        {
            KnNullPath check = null_fork(path);
            null_visit(&check, condition, 0);
            KnNullPath breaks = null_fork(&check), continues = null_fork(&check);
            breaks.exited = continues.exited = 1;
            KnNullPath body = null_fork(&check);
            body.breaks = &breaks;
            body.continues = &continues;
            null_refine(&body, condition, 1);
            null_statement(&body, is_for ? st->v.fors.body : st->v.whiles.body);
            null_join(&continues, &continues, &body);
            if (is_for && !continues.exited) null_visit(&continues, st->v.fors.post, 0);
            int repeat = null_join(path, path, &continues) && !kn_diag_error_count();
            if (!repeat)
            {
                null_refine(&check, condition, 0);
                if (!condition || (condition->kind == EXPR_BOOL && condition->v.int_val)) check.exited = 1;
                null_join(path, &check, &breaks);
            }
            kn_free(body.facts);
            kn_free(continues.facts);
            kn_free(breaks.facts);
            kn_free(check.facts);
            if (!repeat) break;
        }
        path->count = before;
        break;
    }
    case ST_BREAK:
    case ST_CONTINUE:
    {
        KnNullPath *target = st->kind == ST_BREAK ? path->breaks : path->continues;
        if (target) null_join(target, target, path);
        path->exited = 1;
        break;
    }
    case ST_RETURN:
        null_visit(path, st->v.ret.expr, 0);
        null_exit(path);
        path->exited = 1;
        break;
    case ST_THROW:
        null_visit(path, st->v.throws.expr, 0);
        path->exited = 1;
        break;
    default: break;
    }
}

static void null_body(Sema *s, Stmt *body, ParamList *params, ClassDecl *constructor)
{
    if (!null_enabled(s, s->current_unit)) return;
    KnNullPath path = {0};
    path.sema = s;
    if (constructor)
    {
        for (int i = 0; i < constructor->fields.count; ++i)
        {
            Field *field = constructor->fields.items + i;
            if (field->is_static) continue;
            null_storage(s, field->type, field->init, field->line, field->col);
            if (!null_required(field->type)) continue;
            int present = field->init && null_visit(&path, field->init, 1);
            null_declare(&path, field->name, field, present, present, 0);
        }
    }
    for (int i = 0; params && i < params->count; ++i)
    {
        Param *param = params->items + i;
        null_declare(&path, param->name, NULL, 1, !param->type.nullable, param->type.nullable);
        null_visit(&path, param->default_value, null_required(param->type));
    }
    null_statement(&path, body);
    if (!path.exited) null_exit(&path);
    kn_free(path.facts);
}

static void null_global(Sema *s, Type type, Expr *init, int line, int col)
{
    if (!null_enabled(s, s->current_unit)) return;
    if (!init && null_required(type))
        sema_error(s, line, col, 1, "Uninitialized Reference", "A reference must be initialized before use");
    KnNullPath path = {0};
    path.sema = s;
    null_visit(&path, init, null_required(type));
    null_storage(s, type, init, line, col);
}
