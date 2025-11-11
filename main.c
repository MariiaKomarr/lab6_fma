#include <stdio.h>
#include <string.h>
#include <clang-c/Index.h>

typedef struct {
    CXTranslationUnit tu;
    int count;
    char function_names[1000][256];
    int name_count;
} Context;

typedef struct {
    int has_infinite;
} LoopSearchContext;


int isCoroutineFunction(CXCursor func, CXTranslationUnit tu) {
    CXSourceRange range = clang_getCursorExtent(func);

    CXToken *tokens = NULL;
    unsigned num_tokens = 0;
    clang_tokenize(tu, range, &tokens, &num_tokens);

    int is_coroutine = 0;

    for (unsigned i = 0; i < num_tokens; i++) {
        CXString token_spelling = clang_getTokenSpelling(tu, tokens[i]);
        const char *token_str = clang_getCString(token_spelling);

        if (token_str &&
            (strcmp(token_str, "co_await") == 0 ||
             strcmp(token_str, "co_yield") == 0 ||
             strcmp(token_str, "co_return") == 0)) {
            is_coroutine = 1;
            clang_disposeString(token_spelling);
            break;
        }

        clang_disposeString(token_spelling);
    }

    clang_disposeTokens(tu, tokens, num_tokens);

    return is_coroutine;
}

enum CXChildVisitResult whileCondVisitor(CXCursor child,
                                         CXCursor parent,
                                         CXClientData client_data) {
    (void)parent;
    LoopSearchContext *ctx = (LoopSearchContext *)client_data;

    enum CXCursorKind k = clang_getCursorKind(child);
    if (k == CXCursor_CXXBoolLiteralExpr) {
        CXTranslationUnit tu = clang_Cursor_getTranslationUnit(child);
        CXSourceRange range = clang_getCursorExtent(child);

        CXToken *tokens = NULL;
        unsigned num_tokens = 0;
        clang_tokenize(tu, range, &tokens, &num_tokens);

        for (unsigned i = 0; i < num_tokens; ++i) {
            CXString spelling = clang_getTokenSpelling(tu, tokens[i]);
            const char *s = clang_getCString(spelling);
            if (s && strcmp(s, "true") == 0) {
                ctx->has_infinite = 1;
                clang_disposeString(spelling);
                break;
            }
            clang_disposeString(spelling);
        }

        clang_disposeTokens(tu, tokens, num_tokens);

        return CXChildVisit_Break;
    }

    return CXChildVisit_Break;
}

enum CXChildVisitResult infiniteLoopVisitor(CXCursor cursor,
                                            CXCursor parent,
                                            CXClientData client_data) {
    (void)parent;
    LoopSearchContext *ctx = (LoopSearchContext *)client_data;

    if (ctx->has_infinite) {
        return CXChildVisit_Break;
    }

    enum CXCursorKind kind = clang_getCursorKind(cursor);

    if (kind == CXCursor_WhileStmt) {
        clang_visitChildren(cursor, whileCondVisitor, ctx);
        if (ctx->has_infinite) {
            return CXChildVisit_Break;
        }
    }

    return CXChildVisit_Recurse;
}

int hasInfiniteLoop(CXCursor func) {
    LoopSearchContext ctx;
    ctx.has_infinite = 0;

    clang_visitChildren(func, infiniteLoopVisitor, &ctx);

    return ctx.has_infinite;
}

enum CXChildVisitResult visitor(CXCursor cursor,
                                CXCursor parent,
                                CXClientData client_data) {
    (void)parent;
    Context *context = (Context *)client_data;

    enum CXCursorKind kind = clang_getCursorKind(cursor);

    if ((kind == CXCursor_FunctionDecl || kind == CXCursor_CXXMethod) &&
        clang_isCursorDefinition(cursor)) {

        CXString func_name = clang_getCursorSpelling(cursor);
        const char *func_name_str = clang_getCString(func_name);

        int is_coroutine = isCoroutineFunction(cursor, context->tu);

        int has_infinite = hasInfiniteLoop(cursor);

        if (is_coroutine && has_infinite) {
            context->count++;
            if (func_name_str && context->name_count < 1000) {
                strncpy(context->function_names[context->name_count],
                        func_name_str, 255);
                context->function_names[context->name_count][255] = '\0';
                context->name_count++;
            }

            printf("Found coroutine with infinite loop: %s\n",
                   func_name_str ? func_name_str : "<unnamed>");
        }

        clang_disposeString(func_name);
    }

    return CXChildVisit_Recurse;
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <cpp_file>\n", argv[0]);
        fprintf(stderr, "Example: %s my_file.cpp\n", argv[0]);
        return 1;
    }

    const char *filename = argv[1];

    CXIndex index = clang_createIndex(0, 0);
    if (!index) {
        fprintf(stderr, "Error: Failed to create clang index\n");
        return 1;
    }

    const char *args[] = {"-std=c++20"};
    CXTranslationUnit tu = clang_parseTranslationUnit(
        index,
        filename,
        args,
        1,
        NULL,
        0,
        CXTranslationUnit_None
    );

    if (!tu) {
        fprintf(stderr, "Error: Failed to parse translation unit '%s'\n", filename);
        clang_disposeIndex(index);
        return 1;
    }


    Context context;
    memset(&context, 0, sizeof(Context));
    context.tu = tu;

    CXCursor root_cursor = clang_getTranslationUnitCursor(tu);

    printf("Analyzing file: %s\n", filename);
    printf("Looking for coroutine functions with while(true)...\n\n");

    clang_visitChildren(root_cursor, visitor, &context);

    printf("\nAnalysis complete.\n");
    printf("Number of coroutine functions with while(true): %d\n", context.count);

    if (context.count > 0) {
        printf("\nFunction names:\n");
        for (int i = 0; i < context.name_count; i++) {
            printf("  - %s\n", context.function_names[i]);
        }
    }

    clang_disposeTranslationUnit(tu);
    clang_disposeIndex(index);

    return 0;
}


