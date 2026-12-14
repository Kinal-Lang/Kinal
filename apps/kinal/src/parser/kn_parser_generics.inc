// Nominal template expansion. Keep Token.start and source positions intact;
// the parser and normal semantic passes still own all concrete declarations.
typedef struct { Token *p; int n, cap; } GenTokens;
typedef struct GenFile GenFile;
typedef struct GenUse GenUse;
typedef struct GenName GenName;
struct GenFile {
    const KnSource *src;
    GenTokens input, output;
    const char *unit;
    int candidate;
    ImportList imports;
    GenFile *next;
};
typedef struct GenOwner {
    Token name;
    struct GenOwner *next;
} GenOwner;

static void gen_add_owner(GenOwner **list, Token owner)
{
    GenOwner *entry=(GenOwner *)kn_malloc(sizeof(*entry));
    entry->name=owner;
    entry->next=*list;
    *list=entry;
}

struct GenUse {
    GenOwner *owners;
    const char *symbol;
    GenFile *origin;
    const char *definition_unit;
    const char *nominal_unit;
    GenTokens *args;
    int count;
    GenUse *next;
};
enum { GEN_TYPE=1, GEN_METHOD=2, GEN_FUNC=4, GEN_SLOT=8, GEN_DEPENDENT=16 };
struct GenName {
    Token name;
    int kinds, type_arity;
    GenUse *uses;
    GenOwner *owners;
    GenName *next;
};
typedef struct GenSignature {
    GenFile *definition;
    Token name, owner;
    GenTokens variables;
    GenTokens *patterns;
    int variadic;
    Token *parameters;
    int count;
    struct GenSignature *next;
} GenSignature;

typedef struct GenTypeDecl {
    GenFile *file;
    Token name;
    int arity;
    struct GenTypeDecl *next;
} GenTypeDecl;

struct KnTemplateBatch {
    GenTypeDecl *types;
    GenSignature *signatures;
    GenFile *first, *last, *current;
    KnTemplateBound *bounds;
    GenName *names;
    int revision, failed;
};
typedef struct { int name, close, end, kind, arity; } GenHeader;

static TokenType gen_kind(GenTokens s, int i)
{
    return i >= 0 && i < s.n ? s.p[i].type : TOK_EOF;
}

static int gen_name(TokenType k) { return k == TOK_ID || k == TOK_SET; }

static int gen_same(Token a, Token b)
{
    return a.length == b.length && !kn_strncmp(a.start,b.start,a.length);
}

static void gen_push(GenTokens *s, Token t) { tok_push(&s->p,&s->n,&s->cap,t); }

static void gen_error(KnTemplateBatch *batch, const KnSource *src, Token t, const char *detail)
{
    if (!batch->failed)
        kn_diag_report(src, KN_STAGE_PARSER, t.line, t.col, (int)t.length, "Generic declaration", detail, 0);
    batch->failed = 1;
}

static int gen_close(GenTokens s, int open, TokenType left, TokenType right)
{
    int depth = 1;
    for (int i=open+1; i<s.n; ++i)
    {
        TokenType k = s.p[i].type;
        if (k == left) ++depth;
        if (k == right && --depth == 0) return i;
        if (left == TOK_LT && (k == TOK_LBRACE || k == TOK_RBRACE || k == TOK_SEMI ||
            k == TOK_ASSIGN)) break;
    }
    return -1;
}

static GenTokens gen_angles(GenTokens in)
{
    GenTokens out = {0};
    for (int i = 0; i + 1 < in.n; ++i)
        if (in.p[i].type == TOK_FUNCTION && in.p[i+1].type == TOK_LT)
        {
            int level = 1;
            for (int j = i + 2; j < in.n && level; ++j)
            {
                TokenType k = in.p[j].type;
                if (k == TOK_LT) ++level;
                if (k == TOK_GT) --level;
                if (k == TOK_SEMI || k == TOK_LBRACE) break;
                if (level == 1 && k == TOK_LPAREN && gen_kind(in,j+1) != TOK_NUMBER)
                {
                    in.p[i].type = TOK_ID;
                    break;
                }
            }
        }
    for (int i=0; i<in.n; ++i)
    {
        Token t = in.p[i];
        if ((t.type == TOK_LT || t.type == TOK_SHL) && gen_name(gen_kind(in,i-1)))
        {
            int depth = 0, end = -1, split = 0;
            for (int j=i; j<in.n; ++j)
            {
                TokenType k = in.p[j].type;
                if (k == TOK_LT) ++depth;
                else if (k == TOK_GT) --depth;
                else if (k == TOK_SHL) { depth+=2; split=1; }
                else if (k == TOK_SHR) { depth-=2; split=1; }
                else if (k == TOK_SEMI || k == TOK_LBRACE || k == TOK_RBRACE || k == TOK_ASSIGN ||
                         k == TOK_ANDAND || k == TOK_OROR) break;
                if (depth <= 0)
                {
                    TokenType next=gen_kind(in,j+1);
                    if (!depth && split && next!=TOK_NUMBER &&
                        (t.type!=TOK_SHL || next==TOK_LPAREN)) end=j;
                    break;
                }
            }
            if (end > i)
            {
                for (; i<=end; ++i)
                {
                    Token part = in.p[i];
                    if (part.type == TOK_SHL || part.type == TOK_SHR)
                    {
                        part.length = 1;
                        part.type = part.type == TOK_SHL ? TOK_LT : TOK_GT;
                        gen_push(&out,part);
                        ++part.start;
                        ++part.col;
                    }
                    gen_push(&out,part);
                }
                --i;
                continue;
            }
        }
        gen_push(&out,t);
    }
    return out;
}

static int gen_modifier(TokenType k)
{
    return k == TOK_PUBLIC || k == TOK_PRIVATE || k == TOK_PROTECTED || k == TOK_INTERNAL ||
        k == TOK_STATIC || k == TOK_SAFE || k == TOK_TRUSTED || k == TOK_UNSAFE || k == TOK_ASYNC ||
        k == TOK_ABSTRACT || k == TOK_SEALED || k == TOK_VIRTUAL || k == TOK_OVERRIDE || k == TOK_DELEGATE;
}

static int gen_header(GenTokens s, int start, int depth, GenHeader *h)
{
    if (gen_kind(s,start-1)==TOK_DOT) return 0;
    int i=start, slot=0;
    while (gen_kind(s,i) == TOK_LBRACKET)
    {
        i = gen_close(s, i, TOK_LBRACKET, TOK_RBRACKET);
        if (i < 0) return 0;
        ++i;
    }
    while (gen_modifier(gen_kind(s,i)))
    {
        if (s.p[i].type == TOK_DELEGATE) slot=1;
        ++i;
    }
    TokenType k = gen_kind(s,i);
    if (k == TOK_CLASS || k == TOK_STRUCT || k == TOK_INTERFACE)
    {
        h->kind=GEN_TYPE;
        ++i;
    }
    else if (k == TOK_FUNCTION)
    {
        h->kind = slot ? GEN_SLOT : depth ? GEN_METHOD : GEN_FUNC;
        ++i;
        while (i<s.n && s.p[i].type != TOK_LPAREN && s.p[i].type != TOK_SEMI &&
               s.p[i].type != TOK_LBRACE)
        {
            if (s.p[i].type == TOK_LT)
            {
                i = gen_close(s, i, TOK_LT, TOK_GT);
                if (i < 0) return 0;
            }
            ++i;
        }
        if (gen_kind(s,i-1) != TOK_GT) return 0;
        int level=1;
        for (i-=2; i>start && level>0; --i)
        {
            if (s.p[i].type == TOK_GT) ++level;
            if (s.p[i].type == TOK_LT) --level;
        }
    }
    else return 0;
    if (!gen_name(gen_kind(s,i)) || gen_kind(s,i+1) != TOK_LT) return 0;
    h->name=i;
    h->close=gen_close(s,i+1,TOK_LT,TOK_GT);
    if (h->close < i+3 || (h->close-i)%2 == 0) return 0;
    h->arity=(h->close-i-1)/2;
    for (int j=i+2; j<h->close; j+=2)
        if (!gen_name(s.p[j].type) || (j+1<h->close && s.p[j+1].type != TOK_COMMA)) return 0;
    i=h->close+1;
    while (i<s.n && s.p[i].type != TOK_LBRACE && s.p[i].type != TOK_SEMI) ++i;
    if (gen_kind(s,i) == TOK_LBRACE) i=gen_close(s,i,TOK_LBRACE,TOK_RBRACE);
    if (i<=h->close || i>=s.n) return 0;
    h->end=i+1;
    return 1;
}

static GenName *gen_lookup(KnTemplateBatch *b, Token name, int create)
{
    for (GenName *p=b->names; p; p=p->next)
        if (gen_same(p->name,name)) return p;
    if (!create) return 0;
    GenName *p=(GenName *)kn_malloc(sizeof(*p));
    kn_memset(p,0,sizeof(*p));
    p->name=name;
    p->next=b->names;
    b->names=p;
    return p;
}

static void gen_include(KnTemplateBatch *b, const KnSource *src, GenTokens tokens, int candidate)
{
    GenFile *f=(GenFile *)kn_malloc(sizeof(*f));
    kn_memset(f,0,sizeof(*f));
    f->src=src;
    f->candidate=candidate;
    // gen_angles also gives deferred files a private copy. Parsing the
    // discovery prologue may replace the original token array.
    f->input=gen_angles(tokens);
    if (!b->first) b->first=f;
    else b->last->next=f;
    b->last=f;
    GenTokens s=f->input;
    Token owner={0};
    int depth=0;
    for (int i=0; i<s.n; ++i)
    {
        TokenType k=s.p[i].type;
        if (k == TOK_LBRACE) ++depth;
        if (k == TOK_RBRACE) --depth;
        if (depth == 0 && (k == TOK_CLASS || k == TOK_STRUCT || k == TOK_INTERFACE || k == TOK_ENUM) &&
            gen_name(gen_kind(s, i+1)))
        {
            GenTypeDecl *decl = (GenTypeDecl *)kn_malloc(sizeof(*decl));
            decl->file = f;
            decl->name = s.p[i+1];
            decl->arity = 0;
            decl->next = b->types;
            b->types = decl;
        }
        if (!candidate) continue;
        if (k!=TOK_CLASS && k!=TOK_STRUCT && k!=TOK_INTERFACE && k!=TOK_FUNCTION && k!=TOK_DELEGATE) continue;
        if (depth==0 && (k==TOK_CLASS || k==TOK_STRUCT || k==TOK_INTERFACE) &&
            gen_name(gen_kind(s,i+1))) owner=s.p[i+1];
        GenHeader h;
        if (!gen_header(s,i,depth,&h)) continue;
        GenName *name=gen_lookup(b,s.p[h.name],1);
        name->kinds |= h.kind;
        if (h.kind==GEN_METHOD) gen_add_owner(&name->owners,owner);
        for (int a=h.name+2; a<h.close; a+=2)
            for (int j=h.name+2; j<a; j+=2)
                if (gen_same(s.p[a],s.p[j]))
                    gen_error(b,src,s.p[a],"Duplicate type parameter");
        if (h.kind==GEN_TYPE && b->types && gen_same(b->types->name,s.p[h.name])) b->types->arity=h.arity;
        if (h.kind==GEN_SLOT)
            for (int j=h.close+1; j+1<h.end; ++j)
                if (s.p[j].type==TOK_BY && s.p[j+1].length==1 && *s.p[j+1].start=='C')
                    gen_error(b,src,s.p[h.name],"A C ABI delegate must have a concrete signature");
        i=h.close;
    }
}

static Token gen_symbol(Token t, const char *symbol)
{
    t.type=TOK_ID;
    t.start=symbol;
    t.length=kn_strlen(symbol);
    return t;
}

static int gen_has_owner(GenOwner *list, Token owner)
{
    for (; list; list=list->next)
        if (!list->name.length || (owner.length && gen_same(list->name,owner))) return 1;
    return 0;
}

static const char *gen_unit(GenFile *file)
{
    return file && file->unit ? file->unit : "";
}

static void gen_index_signature(KnTemplateBatch *b, GenTokens tokens, int begin, GenHeader h, Token owner)
{
    Token name = tokens.p[h.name];
    for (GenSignature *it = b->signatures; it; it = it->next)
        if (it->definition == b->current && it->name.line == name.line && it->name.col == name.col &&
            (owner.length == 0 ? !it->owner.length : gen_same(it->owner, owner))) return;
    GenSignature *sig = (GenSignature *)kn_malloc(sizeof(*sig));
    kn_memset(sig, 0, sizeof(*sig));
    sig->definition = b->current;
    for (int i = begin; i + 2 < h.name; ++i)
        if (gen_kind(tokens, i) == TOK_LBRACKET && token_text_eq(&tokens.p[i+1], "Variadic") &&
            (gen_kind(tokens, i+2) == TOK_RBRACKET || gen_kind(tokens, i+2) == TOK_LPAREN))
            sig->variadic = 1;
    sig->owner = owner;
    sig->name = name;
    for (int i = h.name + 2; i < h.close; i += 2) gen_push(&sig->variables, tokens.p[i]);
    int start = h.close + 2, stop = -1, depth = 0;
    for (int i = start; i < h.end; ++i)
    {
        TokenType k = gen_kind(tokens, i);
        if (!depth && k == TOK_ASSIGN) stop = i;
        if (!depth && (k == TOK_COMMA || k == TOK_RPAREN))
        {
            int slot = (stop < 0 ? i : stop) - 1;
            if (slot > start)
            {
                int index = sig->count++;
                sig->patterns = (GenTokens *)kn_realloc(sig->patterns, (size_t)sig->count * sizeof(GenTokens));
                sig->parameters = (Token *)kn_realloc(sig->parameters, (size_t)sig->count * sizeof(Token));
                sig->parameters[index] = tokens.p[slot];
                sig->patterns[index] = (GenTokens){0};
                for (int p = start; p < slot; ++p) gen_push(&sig->patterns[index], tokens.p[p]);
            }
            if (k == TOK_RPAREN) break;
            start = i + 1;
            stop = -1;
        }
        if (k == TOK_LT || k == TOK_LBRACKET || k == TOK_LPAREN) ++depth;
        if (k == TOK_GT || k == TOK_RBRACKET || k == TOK_RPAREN) --depth;
    }
    sig->next = b->signatures;
    b->signatures = sig;
}

static int gen_matches(GenSignature *sig, const char *unit, const char *owner, const char *name)
{
    if (!token_text_eq(&sig->name, name) || kn_strcmp(gen_unit(sig->definition), unit ? unit : "")) return 0;
    return owner && *owner ? token_text_eq(&sig->owner, owner) : !sig->owner.length;
}

int kn_template_signature(KnTemplateBatch *batch, const char *unit, const char *owner, const char *name)
{
    for (GenSignature *sig = batch ? batch->signatures : 0; sig; sig = sig->next)
        if (gen_matches(sig, unit, owner, name)) return 1;
    return 0;
}

int kn_template_revision(KnTemplateBatch *batch)
{
    return batch && batch->signatures ? batch->revision : -1;
}

static GenTokens gen_type_tokens(const char *identity);

static const char *gen_alias(GenFile *file, Token prefix)
{
    for (int i = 0; i < file->imports.count; ++i)
    {
        ImportMap *m = &file->imports.items[i];
        if (m->kind == IMPORT_ALIAS && m->local && token_text_eq(&prefix, m->local)) return m->module;
    }
    return 0;
}

static GenTypeDecl *gen_type_decl(KnTemplateBatch *b, Token name, const char *unit)
{
    GenTypeDecl *imported = 0;
    for (GenTypeDecl *d = b->types; d; d = d->next)
    {
        if (!gen_same(name, d->name)) continue;
        if (unit)
        {
            if (!kn_strcmp(unit, gen_unit(d->file))) return d;
            continue;
        }
        if (!kn_strcmp(gen_unit(b->current), gen_unit(d->file))) return d;
        for (int i = 0; i < b->current->imports.count; ++i)
        {
            ImportMap *m = &b->current->imports.items[i];
            if (m->kind == IMPORT_OPEN && m->module && !kn_strcmp(m->module, gen_unit(d->file)))
                imported = d;
        }
    }
    return imported;
}

static GenTypeDecl *gen_nominal(KnTemplateBatch *b, GenTokens s, int i)
{
    if (i < 2 || gen_kind(s, i-1) != TOK_DOT) return gen_type_decl(b, s.p[i], 0);
    int first = i - 2;
    while (first >= 2 && gen_kind(s, first-1) == TOK_DOT && gen_name(gen_kind(s, first-2))) first -= 2;
    const char *alias = gen_alias(b->current, s.p[first]);
    char unit[768];
    size_t n = 0;
    for (int j = first; j < i-1; ++j)
    {
        const char *p = j == first && alias ? alias : s.p[j].start;
        size_t len = j == first && alias ? kn_strlen(alias) : s.p[j].length;
        if (n + len >= sizeof(unit)) return 0;
        kn_memcpy(unit+n, p, len);
        n += len;
    }
    unit[n] = 0;
    return gen_type_decl(b, s.p[i], unit);
}

static void gen_canonical_argument(KnTemplateBatch *b, GenTokens *arg)
{
    if (!arg->n || !gen_name(arg->p[0].type)) return;
    int qualified = gen_kind(*arg, 1) == TOK_DOT;
    GenTypeDecl *decl = qualified ? 0 : gen_type_decl(b, arg->p[0], 0);
    const char *prefix = qualified ? gen_alias(b->current, arg->p[0]) : decl ? gen_unit(decl->file) : 0;
    if (!prefix || !*prefix) return;
    GenTokens result = gen_type_tokens(prefix);
    if (!qualified) gen_push(&result, (Token){TOK_DOT, ".", 1, 1, 1});
    for (int i = qualified ? 1 : 0; i < arg->n; ++i) gen_push(&result, arg->p[i]);
    kn_free(arg->p);
    *arg = result;
}

static const char *gen_request(KnTemplateBatch *b, const KnSource *src, GenName *name, Token site, Token owner,
                               GenTokens *args, int arity, const char *definition_unit, GenTypeDecl *nominal)
{
    const char *nominal_unit = nominal ? gen_unit(nominal->file) : 0;
    if (nominal && arity != nominal->arity)
        gen_error(b,src,site,"Wrong number of type arguments");
    char key[800];
    int pos=snprintf(key,sizeof(key),"%.*s__G",(int)site.length,site.start);
    for (int i=0; i<arity && pos>=0 && pos<768; ++i)
    {
        gen_canonical_argument(b, &args[i]);
        key[pos++]='_';
        for (int j=0; j<args[i].n && pos>=0 && pos<768; ++j)
        {
            Token arg=args[i].p[j];
            char code[24];
            if (!gen_name(arg.type) && arg.type!=TOK_NUMBER &&
                !(arg.type>=TOK_TYPE_VOID && arg.type<=TOK_TYPE_ANY))
            {
                arg.length=(size_t)snprintf(code,sizeof(code),"_%d",(int)arg.type);
                arg.start=code;
            }
            pos+=snprintf(key+pos,sizeof(key)-(size_t)pos,"%d_%.*s",(int)arg.length,(int)arg.length,arg.start);
        }
    }
    if (pos<0 || pos>=768 || b->revision>=4096)
    {
        gen_error(b,src,site,"Generic expansion limit exceeded");
        return "__invalid_generic";
    }
    key[pos]=0;
    for (GenUse *u=name->uses; u; u=u->next)
        if (!kn_strcmp(u->symbol,key) &&
            ((!u->nominal_unit && !nominal_unit) ||
             (u->nominal_unit && nominal_unit && !kn_strcmp(u->nominal_unit, nominal_unit))) &&
            ((!definition_unit && !u->definition_unit) ||
             (definition_unit && u->definition_unit && !kn_strcmp(definition_unit,u->definition_unit) &&
              (owner.length ? gen_same(u->owners->name,owner) : !u->owners->name.length))))
        {
            for (int i=0; i<arity; ++i) kn_free(args[i].p);
            kn_free(args);
            if (!gen_has_owner(u->owners,owner))
            {
                gen_add_owner(&u->owners,owner);
                ++b->revision;
            }
            return u->symbol;
        }
    GenUse *use=(GenUse *)kn_malloc(sizeof(*use));
    use->symbol=dup_token_text(&(Token){TOK_ID,key,(size_t)pos,site.line,site.col});
    use->owners=0;
    gen_add_owner(&use->owners,owner);
    use->args=args;
    use->origin=b->current;
    use->definition_unit=definition_unit;
    use->nominal_unit=nominal_unit;
    use->count=arity;
    use->next=name->uses;
    name->uses=use;
    ++b->revision;
    return use->symbol;
}

static int gen_bounds(KnTemplateBatch *b, GenTokens s, int start, GenHeader h, GenUse *use)
{
    Parser p={0};
    p.toks=s.p;
    p.count=s.n;
    p.pos=start;
    p.src=b->current->src;
    p.unit_name=b->current->unit;
    int *seen=(int *)kn_malloc((size_t)h.arity*sizeof(int));
    kn_memset(seen,0,(size_t)h.arity*sizeof(int));
    do {
        Token id=*cur(&p);
        int index=0;
        while (index<h.arity && !gen_same(id,s.p[h.name+2+2*index])) ++index;
        if (index==h.arity || seen[index] || gen_kind(s,p.pos+1)!=TOK_COLON) {
            gen_error(b,p.src,id,"Unknown or repeated type parameter in Where");
            break;
        }
        seen[index]=1;
        p.pos+=2;
        KnTemplateBound *bound=(KnTemplateBound *)kn_malloc(sizeof(*bound));
        bound->definition=p.src;
        bound->declaration_unit=p.unit_name;
        bound->line=id.line;
        bound->col=id.col;
        bound->required=parse_type(&p);
        GenTokens arg=use->args[index];
        Token eof={0};
        eof.type=TOK_EOF;
        gen_push(&arg,eof);
        use->args[index].p=arg.p;
        use->args[index].cap=arg.cap;
        Parser a={0};
        a.toks=arg.p;
        a.count=arg.n;
        a.src=use->origin->src;
        a.unit_name=use->origin->unit;
        bound->caller=a.src;
        bound->caller_unit=a.unit_name;
        bound->argument=parse_type(&a);
        bound->next=b->bounds;
        b->bounds=bound;
    } while (match(&p,TOK_COMMA));
    kn_free(seen);
    return p.pos-1;
}

static GenTokens gen_substitute(KnTemplateBatch *b, GenTokens s, int start, GenHeader h, GenUse *use)
{
    GenTokens result={0};
    int in_header=1;
    for (int i=start; i<h.end; ++i)
    {
        Token t=s.p[i];
        if (t.type==TOK_LBRACE) in_header=0;
        if (i<h.name && t.type==TOK_STRING && t.length>=2 && i>=2 && token_text_eq(&s.p[i-2],"SymbolName"))
        {
            size_t len = t.length + 1 + kn_strlen(use->symbol);
            char *text = (char *)kn_malloc(len + 1);
            kn_memcpy(text, t.start, t.length - 1);
            text[t.length - 1] = '_';
            kn_memcpy(text + t.length, use->symbol, kn_strlen(use->symbol));
            text[len - 1] = '"';
            text[len] = 0;
            t.start = text;
            t.length = len;
        }
        if (in_header && i>h.close && t.type==TOK_ID && t.length==5 &&
            !kn_strncmp(t.start,"Where",5) && gen_name(gen_kind(s,i+1))) {
            i=gen_bounds(b,s,i+1,h,use);
            continue;
        }
        if (i==h.name)
        {
            gen_push(&result,gen_symbol(t,use->symbol));
            i=h.close;
            continue;
        }
        int replaced=0;
        if (gen_name(t.type) && gen_kind(s,i-1)!=TOK_DOT)
        {
            for (int j=0; j<h.arity; ++j)
            {
                if (!gen_same(t,s.p[h.name+2+2*j])) continue;
                GenTokens arg=use->args[j];
                for (int q=0; q<arg.n; ++q)
                {
                    Token part=arg.p[q];
                    part.line=t.line;
                    part.col=t.col;
                    gen_push(&result,part);
                }
                replaced=1;
                break;
            }
        }
        if (!replaced) gen_push(&result,t);
    }
    return result;
}

static void gen_render(KnTemplateBatch *b, const KnSource *src, GenTokens s, int start, int end,
                       GenTokens *out, int depth, int nest)
{
    if (nest>48)
    {
        if (start<end) gen_error(b,src,s.p[start],"Generic expansion depth exceeded");
        return;
    }
    Token owner={0};
    for (int i=start; i<end && !b->failed; ++i)
    {
        Token t=s.p[i];
        if (!depth && (t.type==TOK_CLASS || t.type==TOK_STRUCT || t.type==TOK_INTERFACE) &&
            gen_name(gen_kind(s,i+1))) owner=s.p[i+1];
        if (t.type==TOK_RBRACE && depth==1) owner=(Token){0};
        if (t.type==TOK_LBRACE) ++depth;
        if (t.type==TOK_RBRACE) --depth;
        GenHeader h;
        if (gen_header(s,i,depth,&h) && h.end<=end)
        {
            GenName *name=gen_lookup(b,s.p[h.name],0);
            if (h.kind == GEN_METHOD || (h.kind == GEN_FUNC && name && (name->kinds & GEN_DEPENDENT)))
                gen_index_signature(b, s, i, h, h.kind == GEN_METHOD ? owner : (Token){0});
            for (GenUse *u=name ? name->uses : 0; u; u=u->next)
            {
                if (u->nominal_unit && (h.kind != GEN_TYPE || kn_strcmp(u->nominal_unit,gen_unit(b->current)))) continue;
                if (u->definition_unit && (kn_strcmp(u->definition_unit,gen_unit(b->current)) ||
                    (u->owners->name.length ? h.kind != GEN_METHOD : h.kind != GEN_FUNC))) continue;
                if (u->count!=h.arity || !gen_has_owner(u->owners,owner)) continue;
                GenTokens concrete=gen_substitute(b,s,i,h,u);
                gen_render(b,src,concrete,0,concrete.n,out,depth,nest+1);
                kn_free(concrete.p);
            }
            if (h.kind==GEN_FUNC && name && !(name->kinds & GEN_DEPENDENT))
            {
                // Preserve the type parameters for normal semantic inference.
                int j=i;
                while (j<h.name && s.p[j].type!=TOK_FUNCTION) gen_push(out,s.p[j++]);
                gen_push(out,s.p[j++]);
                gen_render(b,src,s,j,h.name,out,depth,nest+1);
                for (j=h.name; j<=h.close; ++j) gen_push(out,s.p[j]);
                gen_render(b,src,s,h.close+1,h.end,out,depth,nest+1);
            }
            i=h.end-1;
            continue;
        }
        if (gen_name(t.type) && gen_kind(s,i+1)==TOK_LT)
        {
            GenName *name=gen_lookup(b,t,0);
            int close=name ? gen_close(s,i+1,TOK_LT,TOK_GT) : -1;
            if (close>i+1 && close<end)
            {
                TokenType after=gen_kind(s,close+1);
                int ref=after==TOK_SEMI || after==TOK_COMMA || after==TOK_RPAREN || after==TOK_RBRACE;
                if ((name->kinds & (GEN_TYPE|GEN_SLOT)) ||
                    ((name->kinds & GEN_FUNC) && ref))
                {
                    int level=0, from=i+2, count=0;
                    GenTokens *args=0;
                    for (int j=from; j<=close; ++j)
                    {
                        TokenType k=s.p[j].type;
                        if (j==close || (k==TOK_COMMA && level==0))
                        {
                            if (from==j) { gen_error(b,src,t,"Expected a type argument"); return; }
                            args=(GenTokens *)kn_realloc(args,(size_t)(count+1)*sizeof(*args));
                            args[count]=(GenTokens){0};
                            gen_render(b,src,s,from,j,&args[count++],depth,nest+1);
                            from=j+1;
                        }
                        else if (k==TOK_LT) ++level;
                        else if (k==TOK_GT) --level;
                    }
                    gen_push(out,gen_symbol(t,gen_request(b,src,name,t,(Token){0},args,count,0,gen_nominal(b,s,i))));
                    i=close;
                    continue;
                }
            }
        }
        gen_push(out,t);
    }
}

// A nominal application depending on a formal needs token substitution
// before its parameter and return types can be parsed.
static void gen_dependencies(KnTemplateBatch *b, GenTokens s)
{
    int depth=0;
    for (int i=0; i<s.n; ++i)
    {
        TokenType k=s.p[i].type;
        if (k==TOK_LBRACE) ++depth;
        if (k==TOK_RBRACE) --depth;
        if (depth || k!=TOK_FUNCTION) continue;
        GenHeader h;
        if (!gen_header(s,i,0,&h)) continue;
        for (int j=i+1; j<h.end; ++j)
        {
            if (j==h.name || gen_kind(s,j+1)!=TOK_LT) continue;
            GenName *target=gen_lookup(b,s.p[j],0);
            if (!target || (!(target->kinds & (GEN_TYPE|GEN_SLOT)) &&
                !((target->kinds & GEN_METHOD) && gen_kind(s,j-1)==TOK_DOT))) continue;
            int close=gen_close(s,j+1,TOK_LT,TOK_GT);
            for (int q=j+2; q<close; ++q)
                for (int a=h.name+2; a<h.close; a+=2)
                    if (gen_same(s.p[q],s.p[a]))
                        gen_lookup(b,s.p[h.name],1)->kinds |= GEN_DEPENDENT;
        }
        i=h.end-1;
    }
}

static void gen_expand(KnTemplateBatch *b)
{
    for (GenFile *f=b->first; f; f=f->next) if (f->candidate) gen_dependencies(b,f->input);
    int previous=-1;
    for (int round=0; previous!=b->revision && !b->failed; ++round)
    {
        if (round>=48)
        {
            gen_error(b,b->first->src,b->first->input.p[0],"Recursive type specialization");
            break;
        }
        previous=b->revision;
        b->bounds=0;
        for (GenFile *f=b->first; f && !b->failed; f=f->next)
        {
            if (!f->candidate) continue;
            b->current=f;
            f->output.n=0;
            gen_render(b,f->src,f->input,0,f->input.n,&f->output,0,0);
        }
    }
}

static int gen_candidate(GenTokens s)
{
    for (int i=1; i<s.n; ++i)
    {
        TokenType k=s.p[i].type;
        if (k == TOK_LT && s.p[i-1].type == TOK_FUNCTION) return 1;
        if ((k!=TOK_LT && k!=TOK_SHL) || !gen_name(s.p[i-1].type)) continue;
        for (int j=i+1; j<s.n; ++j)
        {
            TokenType next=s.p[j].type;
            if (next==TOK_GT || next==TOK_SHR) return 1;
            if (next==TOK_SEMI || next==TOK_LBRACE || next==TOK_RBRACE ||
                next==TOK_ANDAND || next==TOK_OROR) break;
        }
    }
    return 0;
}

// The sema caller supplies resolved type identities, never expression text.
static GenTokens gen_type_tokens(const char *identity)
{
    GenTokens tokens = {0};
    if (!identity) return tokens;
    Lexer lexer;
    lex_init(&lexer, identity);
    for (;;)
    {
        Token t = lex_next(&lexer);
        if (t.type == TOK_FUNCTION) t.type = TOK_ID;
        if (t.type == TOK_EOF) break;
        if (t.type == TOK_SHL || t.type == TOK_SHR)
        {
            t.type = t.type == TOK_SHL ? TOK_LT : TOK_GT;
            t.length = 1;
            gen_push(&tokens, t);
            ++t.start;
        }
        gen_push(&tokens, t);
    }
    return tokens;
}

static int gen_type_end(GenTokens s, int i)
{
    int depth = 0;
    for (; i < s.n; ++i)
    {
        TokenType k = s.p[i].type;
        if (!depth && (k == TOK_COMMA || k == TOK_GT || k == TOK_RPAREN || k == TOK_LPAREN)) break;
        if (k == TOK_LT || k == TOK_LBRACKET) ++depth;
        if (k == TOK_GT || k == TOK_RBRACKET) --depth;
    }
    return i;
}

static int gen_unify(GenSignature *sig, GenTokens formal, GenTokens actual, GenTokens *inferred, int depth)
{
    if (!actual.n || !formal.n || depth > 48) return 0;
    if (formal.n == 1)
    {
        for (int i = 0; i < sig->variables.n; ++i)
        {
            if (!gen_same(sig->variables.p[i], formal.p[0])) continue;
            if (!inferred[i].n)
            {
                for (int j = 0; j < actual.n; ++j) gen_push(&inferred[i], actual.p[j]);
                return 1;
            }
            if (inferred[i].n != actual.n) return 0;
            for (int j = 0; j < actual.n; ++j)
                if (!gen_same(inferred[i].p[j], actual.p[j])) return 0;
            break;
        }
        return 1;
    }
    TokenType suffix = formal.p[formal.n - 1].type;
    if (suffix == TOK_RBRACKET || suffix == TOK_STAR || suffix == TOK_QUESTION)
    {
        if (actual.p[actual.n - 1].type != suffix) return 0;
        --actual.n;
        --formal.n;
        if (suffix == TOK_RBRACKET)
        {
            while (formal.n && formal.p[--formal.n].type != TOK_LBRACKET) {}
            while (actual.n && actual.p[--actual.n].type != TOK_LBRACKET) {}
        }
        return gen_unify(sig, formal, actual, inferred, depth + 1);
    }
    int f = 0, a = 0;
    while (f < formal.n && formal.p[f].type != TOK_LT) ++f;
    if (f == formal.n) return 1;
    while (a < actual.n && actual.p[a].type != TOK_LT) ++a;
    if (a == actual.n || (f && (!a || !gen_same(formal.p[f-1], actual.p[a-1])))) return 0;
    ++f;
    ++a;
    while (f < formal.n && a < actual.n)
    {
        int fe = gen_type_end(formal, f), ae = gen_type_end(actual, a);
        if (fe != f || ae != a)
        {
            if (!gen_unify(sig, (GenTokens){formal.p + f, fe - f, 0},
                          (GenTokens){actual.p + a, ae - a, 0}, inferred, depth + 1)) return 0;
        }
        f = fe + 1;
        a = ae + 1;
    }
    return f >= formal.n && a >= actual.n;
}

const char *kn_template_demand(KnTemplateBatch *b, const KnSource *src, const char *unit,
                               const char *owner, const char *name, const NameList *names,
                               const ExprList *arguments, const char **actual, int count, int explicit_args, int line, int col)
{
    if (!b) return 0;
    Token missing = {0};
    for (GenSignature *sig = b->signatures; sig; sig = sig->next)
    {
        if (!gen_matches(sig, unit, owner, name)) continue;
        int arity = sig->variables.n;
        missing = sig->variables.p[0];
        if (explicit_args && count != arity) continue;
        GenTokens *inferred = (GenTokens *)kn_malloc((size_t)arity * sizeof(*inferred));
        kn_memset(inferred, 0, (size_t)arity * sizeof(*inferred));
        int ok = 1;
        int rest = 0;
        for (int i = 0; i < count && ok; ++i)
        {
            Expr *arg = !explicit_args && arguments && i < arguments->count ? arguments->items[i] : 0;
            int expand = arg && arg->is_expansion;
            if (expand && sig->variadic && sig->count) rest = 1;
            if (!actual[i] || (expand && arg->kind == EXPR_ARRAY && !arg->v.array.items.count)) continue;
            GenTokens value = gen_type_tokens(actual[i]);
            if (explicit_args) { inferred[i] = value; continue; }
            int slot = i;
            if (names && i < names->count && names->items[i])
            {
                for (slot = 0; slot < sig->count; ++slot)
                    if (token_text_eq(&sig->parameters[slot], names->items[i])) break;
            }
            if (sig->variadic && sig->count && slot >= sig->count - 1) rest = 1;
            if (rest) slot = sig->count - 1;
            if (slot < sig->count)
            {
                GenTokens formal = sig->patterns[slot];
                if (rest && !expand && formal.n > 2 &&
                    formal.p[formal.n - 2].type == TOK_LBRACKET && formal.p[formal.n - 1].type == TOK_RBRACKET)
                    formal.n -= 2;
                ok = gen_unify(sig, formal, value, inferred, 0);
            }
            kn_free(value.p);
        }
        for (int i = 0; i < arity; ++i)
            if (!inferred[i].n) { missing = sig->variables.p[i]; ok = 0; break; }
        if (ok)
        {
            b->current = sig->definition;
            for (GenFile *file = b->first; file; file = file->next)
                if (file->src == src) { b->current = file; break; }
            for (int i = 0; i < arity; ++i)
            {
                GenTokens value = inferred[i];
                inferred[i] = (GenTokens){0};
                gen_render(b, src, value, 0, value.n, &inferred[i], 0, 0);
                kn_free(value.p);
            }
            GenName *target = gen_lookup(b, sig->name, 0);
            return gen_request(b, src, target, sig->name, sig->owner, inferred, arity, gen_unit(sig->definition), 0);
        }
        for (int i = 0; i < arity; ++i) kn_free(inferred[i].p);
        kn_free(inferred);
    }
    if (missing.length)
    {
        char detail[256];
        snprintf(detail, sizeof(detail), "Cannot infer consistent type argument for %.*s",
                 (int)missing.length, missing.start);
        kn_diag_report(src, KN_STAGE_SEMA, line, col, 1, "Generic Function",
                       explicit_args ? "Wrong number of type arguments" : detail, 0);
    }
    return 0;
}
