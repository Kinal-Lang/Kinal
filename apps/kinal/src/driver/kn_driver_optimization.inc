static int parse_lto_mode(const char *text, int *out)
{
    if (!out) return 0;
    if (!text || !text[0] || str_eq_ci(text, "full") || str_eq_ci(text, "on"))
    {
        *out = KN_LTO_FULL;
        return 1;
    }
    if (str_eq_ci(text, "off") || str_eq_ci(text, "none"))
    {
        *out = KN_LTO_OFF;
        return 1;
    }
    if (str_eq_ci(text, "thin"))
    {
        *out = KN_LTO_THIN;
        return 1;
    }
    return 0;
}

static bool native_level(KnOptimization *opt, const char *text)
{
    const char *levels[] = {"O0", "O1", "O2", "O3", "Os", "Oz"};
    for (unsigned i = 0; i < sizeof(levels)/sizeof(levels[0]); ++i)
        if (str_eq_ci(text, levels[i]))
        {
            copy_str(opt->level, sizeof(opt->level), levels[i]);
            return true;
        }
    return false;
}

static bool native_cpu(KnOptimization *opt, const char *text)
{
    if (!text[0] || kn_strlen(text) >= sizeof(opt->cpu)) return false;
    for (size_t i = 0; text[i]; ++i)
    {
        char c = text[i];
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        if (!(c >= 'a' && c <= 'z') && !(c >= '0' && c <= '9') &&
            c != '_' && c != '-' && c != '.' && c != '+') return false;
        opt->cpu[i] = c;
    }
    opt->cpu[kn_strlen(text)] = 0;
    return true;
}

static int parse_native_option(KnOptimization *opt, int argc, char **argv, int *index)
{
    const char *arg = argv[*index];
    if (!kn_strncmp(arg, "-O", 2))
        return native_level(opt, arg + 1) && !kn_strcmp(arg + 1, opt->level) ? 1 : -1;
    if (!kn_strcmp(arg, "--lto") || !kn_strncmp(arg, "--lto=", 6))
    {
        opt->has_lto = 1;
        return parse_lto_mode(arg[5] ? arg + 6 : "", &opt->lto) ? 1 : -1;
    }
    if (!kn_strcmp(arg, "--cpu") || !kn_strncmp(arg, "--cpu=", 6) ||
        !kn_strcmp(arg, "--pgo-use") || !kn_strncmp(arg, "--pgo-use=", 10))
    {
        int cpu = arg[2] == 'c';
        const char *v = arg + (cpu ? 5 : 9);
        if (*v) ++v;
        else if (*index + 1 < argc && argv[*index + 1][0] != '-') v = argv[++*index];
        if (!v[0]) return -1;
        if (cpu) return native_cpu(opt, v) ? 1 : -1;
        if (kn_strlen(v) >= sizeof(opt->pgo_use)) return -1;
        copy_str(opt->pgo_use, sizeof(opt->pgo_use), v);
        opt->set_pgo = 1;
        return 1;
    }
    if (!kn_strcmp(arg, "--pgo-generate") || !kn_strcmp(arg, "--no-pgo"))
    {
        opt->set_pgo = 1;
        opt->pgo_generate = arg[2] == 'p';
        if (!opt->pgo_generate) opt->pgo_use[0] = 0;
        return 1;
    }
    if (kn_strncmp(arg, "--", 2)) return 0;
    int value = kn_strncmp(arg, "--no-", 5) != 0;
    const char *key = arg + (value ? 2 : 5);
    if (!kn_strcmp(key, "fast-math")) { opt->fast_math = value; opt->set_fast_math = 1; }
    else if (!kn_strcmp(key, "strip")) { opt->strip = value; opt->set_strip = 1; }
    else if (!kn_strcmp(key, "opt-report")) { opt->report = value; opt->set_report = 1; }
    else return 0;
    return 1;
}

static bool native_optimization_active(const KnOptimization *o)
{
    return o->level[0] || o->cpu[0] || o->pgo_use[0] || o->pgo_generate || o->report || o->fast_math;
}

static int check_native_options(const KnCompileConfig *cfg)
{
    const KnOptimization *o = &cfg->optimization;
    int pgo = o->pgo_use[0] || o->pgo_generate;
    const char *error = NULL;
    if (o->pgo_generate && o->pgo_use[0]) error = "PgoGenerate and PgoUse are mutually exclusive";
    else if (pgo && str_eq_ci(o->level, "O0")) error = "PGO requires optimization above O0";
    else if (o->pgo_use[0] && !file_exists(o->pgo_use)) error = "profile data not found";
    else if (pgo && (cfg->env_kind != KN_ENV_HOSTED || cfg->artifact_kind != KN_ARTIFACT_EXE ||
                     !str_eq_ci(cfg->target_triple, default_target_triple())))
        error = "PGO requires a hosted executable for the current host";
    else if (str_eq_ci(o->cpu, "native") && !str_eq_ci(cfg->target_triple, default_target_triple()))
        error = "CPU=native requires the host target";
    else if (o->strip && cfg->artifact_kind == KN_ARTIFACT_STATIC_LIB) error = "cannot strip a static archive";
    else if ((o->strip || o->pgo_generate) && cfg->emit_mode != KN_EMIT_LINK && cfg->emit_mode != KN_EMIT_CHECK)
        error = "strip and PGO generation require a linked output";
    if (!error) return 0;
    kn_write_str(error); kn_write_str("\n");
    return -1;
}

static int optimize_llvm_ir(const KnCompileConfig *cfg, const char *input, const char *output,
                            int emit, int pic, const char *report_base)
{
    const KnOptimization *o = &cfg->optimization;
    char clang[KN_MAX_PATH], cpu[160], target[256], level[8], profile[KN_MAX_PATH+32], report[KN_MAX_PATH+64];
    const char *args[24];
    int count = 0;
    resolve_tool(clang, sizeof(clang), "clang.exe");
    if (!clang[0]) { kn_write_str("clang required for native optimization\n"); return -1; }
    if (kn_strlen(cfg->target_triple) > 224 || kn_strlen(report_base) >= KN_MAX_PATH) return -1;
    size_t n = 0;
    kn_append(target, sizeof(target), &n, "--target=");
    kn_append(target, sizeof(target), &n, cfg->target_triple);
    args[count++] = target;
    args[count++] = "-Wno-override-module";
    args[count++] = "-x"; args[count++] = "ir";
    args[count++] = emit == KN_EMIT_ASSEMBLY || emit == KN_EMIT_LLVM_IR ? "-S" : "-c";
    if (emit == KN_EMIT_LLVM_IR) args[count++] = "-emit-llvm";
    if (pic && !target_is_windows(cfg->target_triple)) args[count++] = "-fPIC";
    n = 0;
    kn_append(level, sizeof(level), &n, "-");
    kn_append(level, sizeof(level), &n, o->level[0] ? o->level : "O2");
    args[count++] = level;
    if (o->cpu[0] && !str_eq_ci(o->cpu, "generic"))
    {
        n = 0;
        kn_append(cpu, sizeof(cpu), &n, str_contains_ci(cfg->target_triple, "aarch64") ? "-mcpu=" : "-march=");
        kn_append(cpu, sizeof(cpu), &n, o->cpu);
        args[count++] = cpu;
    }
    if (cfg->lto_mode && (emit == KN_EMIT_LINK || emit == KN_EMIT_OBJECT))
        args[count++] = cfg->lto_mode == KN_LTO_THIN ? "-flto=thin" : "-flto";
    if (o->pgo_generate) args[count++] = "-fprofile-generate";
    if (o->pgo_use[0])
    {
        n = 0;
        kn_append(profile, sizeof(profile), &n, "-fprofile-use=");
        kn_append(profile, sizeof(profile), &n, o->pgo_use);
        args[count++] = profile;
    }
    if (o->report)
    {
        n = 0;
        kn_append(report, sizeof(report), &n, "-foptimization-record-file=");
        kn_append(report, sizeof(report), &n, report_base);
        kn_append(report, sizeof(report), &n, ".opt.yaml");
        args[count++] = "-fsave-optimization-record";
        args[count++] = report;
        args[count++] = "-foptimization-record-passes=inline|loop-vectorize|slp-vectorizer|loop-unroll";
        kn_write_str("[Optimization] "); kn_write_str(level);
        kn_write_str(" report="); kn_write_str(report_base); kn_write_str(".opt.yaml\n");
    }
    args[count++] = "-o"; args[count++] = output;
    args[count++] = "--"; args[count++] = input;
    return run_native_program(clang, count, args);
}

static int strip_native(const KnCompileConfig *cfg)
{
    if (!cfg->optimization.strip) return 0;
    char tool[KN_MAX_PATH];
    resolve_tool(tool, sizeof(tool), "llvm-strip.exe");
    const char *args[] = {"--strip-all", "--", cfg->out_path};
    return run_native_program(tool, 3, args);
}

static bool add_profile_runtime(const KnCompileConfig *cfg, KnLinkItem *items, int *count, int cap)
{
    if (!cfg->optimization.pgo_generate) return true;
    if (!target_is_windows(cfg->target_triple))
        return link_item_add(items, count, cap, KN_LINK_ITEM_ARG, "-fprofile-generate");
    const char *profile = str_contains_ci(cfg->target_triple, "aarch64")
        ? "runtime/win-arm64/clang_rt.profile-aarch64.lib" :
        (str_contains_ci(cfg->target_triple, "i686") ? "runtime/win-x86/clang_rt.profile-i386.lib" :
        "runtime/win-x64/clang_rt.profile-x86_64.lib");
    char dir[KN_MAX_PATH], path[KN_MAX_PATH];
    if (!get_exe_dir(dir, sizeof(dir)) || !path_join(path, sizeof(path), dir, profile) || !file_exists(path))
    {
        kn_write_str("missing compiler-rt profile runtime: "); kn_write_str(profile); kn_write_str("\n");
        return false;
    }
    return link_item_add(items, count, cap, KN_LINK_ITEM_FILE, dup_str(path));
}
