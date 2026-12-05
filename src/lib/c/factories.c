/*
 * Copyright (C) 2026 Raven Computing
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include <stddef.h>
#include <stdbool.h>
#include <string.h>
#include <assert.h>

#include "tree_sitter/api.h"

#include "reckon/reckon.h"
#include "evaluation.h"
#include "fileio.h"

TSParser* createParserC(void);
TSParser* createParserJava(void);
TSParser* createParserPython(void);
TSParser* createParserJavaScript(void);
TSParser* createParserTypeScript(void);
TSParser* createParserR(void);
TSParser* createParserBash(void);
TSParser* createParserCpp(void);

void evaluateNodeC(TSNode node, NodeEvalTrace* trace);
void evaluateNodeJava(TSNode node, NodeEvalTrace* trace);
void evaluateNodePython(TSNode node, NodeEvalTrace* trace);
void evaluateNodeJavaScript(TSNode node, NodeEvalTrace* trace);
void evaluateNodeTypeScript(TSNode node, NodeEvalTrace* trace);
void evaluateNodeR(TSNode node, NodeEvalTrace* trace);
void evaluateNodeBash(TSNode node, NodeEvalTrace* trace);
void evaluateNodeCpp(TSNode node, NodeEvalTrace* trace);

static const char* LINE_COMMENT_STYLE_SQL = "--";
static const char* LINE_COMMENT_STYLE_SHELL = "#";
static const char* LINE_COMMENT_STYLE_ASSEMBLY = ";";
static const char* LINE_COMMENT_STYLE_DOS_BATCH = "REM ";
static const char* LINE_COMMENT_STYLE_C = "//";

static const char* BLOCK_COMMENT_START_STYLE_XML = "<!--";
static const char* BLOCK_COMMENT_END_STYLE_XML = "-->";
static const char* BLOCK_COMMENT_START_STYLE_C = "/*";
static const char* BLOCK_COMMENT_END_STYLE_C = "*/";

typedef struct FormatFeatures {
    const char* label;
    bool hasLogicalLines;
    bool hasCodeLines;
} FormatFeatures;

static const FormatFeatures FORMAT_FEATURES[RECKON_NUM_SUPPORTED_FORMATS] = {
    [RCN_TEXT_UNFORMATTED] = {"Plain Text", false, false},
    [RCN_TEXT_MARKDOWN] = {"Markdown", false, false},
    [RCN_TEXT_XML] = {"XML", false, true},
    [RCN_TEXT_FXML] = {"FXML", false, true},
    [RCN_TEXT_PROTOBUF] = {"Protocol Buffers", false, true},
    [RCN_TEXT_JSON] = {"JSON", false, false},
    [RCN_TEXT_CSS] = {"CSS", false, true},
    [RCN_TEXT_HTML] = {"HTML", false, true},
    [RCN_TEXT_SQL] = {"SQL", false, true},
    [RCN_TEXT_CMAKE] = {"CMake", false, true},
    [RCN_TEXT_MAKE] = {"Make", false, true},
    [RCN_TEXT_YAML] = {"YAML", false, true},
    [RCN_LANG_ASSEMBLY] = {"Assembly", false, true},
    [RCN_LANG_C] = {"C", true, true},
    [RCN_LANG_JAVA] = {"Java", true, true},
    [RCN_LANG_PYTHON] = {"Python", true, true},
    [RCN_LANG_CPP] = {"C++", true, true},
    [RCN_LANG_CUDA] = {"CUDA", false, true},
    [RCN_LANG_JAVASCRIPT] = {"JavaScript", true, true},
    [RCN_LANG_TYPESCRIPT] = {"TypeScript", true, true},
    [RCN_LANG_R] = {"R", true, true},
    [RCN_LANG_BATCH] = {"DOS Batch", false, true},
    [RCN_LANG_BASH] = {"Shell", true, true},
};

static bool isTextFormatInRange(RcnTextFormat format) {
    return format >= 0 && format < RECKON_NUM_SUPPORTED_FORMATS;
}

static const FormatFeatures* getFeaturesOf(RcnTextFormat format) {
    if (!isTextFormatInRange(format)) {
        return NULL;
    }
    return &FORMAT_FEATURES[format];
}

const char* rcnGetTextFormatLabel(RcnTextFormat format) {
    const FormatFeatures* features = getFeaturesOf(format);
    return features ? features->label : NULL;
}

bool rcnIsLlcCountingSupported(RcnTextFormat format) {
    const FormatFeatures* features = getFeaturesOf(format);
    return features ? features->hasLogicalLines : false;
}

bool rcnIsLocCountingSupported(RcnTextFormat format) {
    const FormatFeatures* features = getFeaturesOf(format);
    return features ? features->hasCodeLines : false;
}

RcnCount getSortMetricValue(
    const RcnCountResultGroup* result,
    RcnSortOption metric
) {
    switch (metric) {
        case RCN_OPT_SORT_NONE:
            return 0;
        case RCN_OPT_SORT_LOGICAL_LINES:
            return result->logicalLines;
        case RCN_OPT_SORT_CODE_LINES:
            return result->codeLines;
        case RCN_OPT_SORT_PHYSICAL_LINES:
            return result->physicalLines;
        case RCN_OPT_SORT_WORDS:
            return result->words;
        case RCN_OPT_SORT_CHARACTERS:
            return result->characters;
        case RCN_OPT_SORT_SOURCE_SIZE:
            return result->sourceSize;
    }
    assert(!"Unhandled RcnSortOption"); // LCOV_EXCL_LINE
    return 0;
}

TSParser* createParser(RcnTextFormat language) {
    switch (language) {
        case RCN_LANG_C:
            return createParserC();
        case RCN_LANG_JAVA:
            return createParserJava();
        case RCN_LANG_PYTHON:
            return createParserPython();
        case RCN_LANG_JAVASCRIPT:
            return createParserJavaScript();
        case RCN_LANG_TYPESCRIPT:
            return createParserTypeScript();
        case RCN_LANG_R:
            return createParserR();
        case RCN_LANG_BASH:
            return createParserBash();
        case RCN_LANG_CPP:
            return createParserCpp();
        default:
            return NULL;
    }
}

NodeVisitor createEvaluationFunction(RcnTextFormat language) {
    switch (language) {
        case RCN_LANG_C:
            return evaluateNodeC;
        case RCN_LANG_JAVA:
            return evaluateNodeJava;
        case RCN_LANG_PYTHON:
            return evaluateNodePython;
        case RCN_LANG_JAVASCRIPT:
            return evaluateNodeJavaScript;
        case RCN_LANG_TYPESCRIPT:
            return evaluateNodeTypeScript;
        case RCN_LANG_R:
            return evaluateNodeR;
        case RCN_LANG_BASH:
            return evaluateNodeBash;
        case RCN_LANG_CPP:
            return evaluateNodeCpp;
        default:
            return NULL;
    }
}

Span getInlineSourceCommentString(RcnTextFormat language) {
    switch (language) {
        case RCN_TEXT_SQL:
            return (Span){
                .ptr=LINE_COMMENT_STYLE_SQL,
                .length=strlen(LINE_COMMENT_STYLE_SQL)
            };
        case RCN_TEXT_CMAKE:
        case RCN_TEXT_MAKE:
        case RCN_TEXT_YAML:
        case RCN_LANG_PYTHON:
        case RCN_LANG_R:
        case RCN_LANG_BASH:
            return (Span){
                .ptr=LINE_COMMENT_STYLE_SHELL,
                .length=strlen(LINE_COMMENT_STYLE_SHELL)
            };
        case RCN_LANG_ASSEMBLY:
            return (Span){
                .ptr=LINE_COMMENT_STYLE_ASSEMBLY,
                .length=strlen(LINE_COMMENT_STYLE_ASSEMBLY)
            };
        case RCN_LANG_BATCH:
            return (Span){
                .ptr=LINE_COMMENT_STYLE_DOS_BATCH,
                .length=strlen(LINE_COMMENT_STYLE_DOS_BATCH)
            };
        case RCN_TEXT_PROTOBUF:
        case RCN_LANG_C:
        case RCN_LANG_JAVA:
        case RCN_LANG_CPP:
        case RCN_LANG_CUDA:
        case RCN_LANG_JAVASCRIPT:
        case RCN_LANG_TYPESCRIPT:
        default:
            return (Span){
                .ptr=LINE_COMMENT_STYLE_C,
                .length=strlen(LINE_COMMENT_STYLE_C)
            };
    }
}

Span getBlockCommentStartString(RcnTextFormat language) {
    switch (language) {
        case RCN_TEXT_HTML:
        case RCN_TEXT_XML:
        case RCN_TEXT_FXML:
            return (Span){
                .ptr=BLOCK_COMMENT_START_STYLE_XML,
                .length=strlen(BLOCK_COMMENT_START_STYLE_XML)
            };
        case RCN_TEXT_CSS:
        case RCN_TEXT_SQL:
        case RCN_TEXT_PROTOBUF:
        case RCN_LANG_C:
        case RCN_LANG_JAVA:
        case RCN_LANG_CPP:
        case RCN_LANG_CUDA:
        case RCN_LANG_JAVASCRIPT:
        case RCN_LANG_TYPESCRIPT:
            return (Span){
                .ptr=BLOCK_COMMENT_START_STYLE_C,
                .length=strlen(BLOCK_COMMENT_START_STYLE_C)
            };
        case RCN_LANG_PYTHON:
        case RCN_LANG_R:
        case RCN_LANG_BASH:
        default:
            return (Span){
                .ptr=NULL,
                .length=0
            };
    }
}

Span getBlockCommentEndString(RcnTextFormat language) {
    switch (language) {
        case RCN_TEXT_HTML:
        case RCN_TEXT_XML:
        case RCN_TEXT_FXML:
            return (Span){
                .ptr=BLOCK_COMMENT_END_STYLE_XML,
                .length=strlen(BLOCK_COMMENT_END_STYLE_XML)
            };
        case RCN_TEXT_CSS:
        case RCN_TEXT_SQL:
        case RCN_TEXT_PROTOBUF:
        case RCN_LANG_C:
        case RCN_LANG_JAVA:
        case RCN_LANG_CPP:
        case RCN_LANG_CUDA:
        case RCN_LANG_JAVASCRIPT:
        case RCN_LANG_TYPESCRIPT:
            return (Span){
                .ptr=BLOCK_COMMENT_END_STYLE_C,
                .length=strlen(BLOCK_COMMENT_END_STYLE_C)
            };
        case RCN_LANG_PYTHON:
        case RCN_LANG_R:
        case RCN_LANG_BASH:
        default:
            return (Span){
                .ptr=NULL,
                .length=0
            };
    }
}

// NOLINTBEGIN(readability-function-cognitive-complexity)
RcnSourceFormatDetection rcnDetectSourceFormat(const RcnSourceFile* file) {
    RcnSourceFormatDetection detection = {
        .isSupportedFormat = false,
        .format = RCN_TEXT_UNFORMATTED // undefined placeholder
    };

    if (!file || !file->name) {
        return detection;
    }

    const char* extension = file->extension ? file->extension : "";
    if (strcmp(extension, "c") == 0 || strcmp(extension, "h") == 0) {
        detection.isSupportedFormat = true;
        detection.format = RCN_LANG_C;
    } else if (strcmp(extension, "java") == 0) {
        detection.isSupportedFormat = true;
        detection.format = RCN_LANG_JAVA;
    } else if (strcmp(extension, "py") == 0) {
        detection.isSupportedFormat = true;
        detection.format = RCN_LANG_PYTHON;
    } else if (strcmp(extension, "js") == 0
        || strcmp(extension, "mjs") == 0
        || strcmp(extension, "cjs") == 0) {
        detection.isSupportedFormat = true;
        detection.format = RCN_LANG_JAVASCRIPT;
    } else if (strcmp(extension, "ts") == 0
        || strcmp(extension, "mts") == 0
        || strcmp(extension, "cts") == 0) {
        detection.isSupportedFormat = true;
        detection.format = RCN_LANG_TYPESCRIPT;
    } else if (strcmp(extension, "sh") == 0
        || strcmp(extension, "bash") == 0) {
        detection.isSupportedFormat = true;
        detection.format = RCN_LANG_BASH;
    } else if (strcmp(extension, "md") == 0
        || strcmp(extension, "markdown") == 0) {
        detection.isSupportedFormat = true;
        detection.format = RCN_TEXT_MARKDOWN;
    } else if (strcmp(extension, "xml") == 0) {
        detection.isSupportedFormat = true;
        detection.format = RCN_TEXT_XML;
    } else if (strcmp(extension, "fxml") == 0) {
        detection.isSupportedFormat = true;
        detection.format = RCN_TEXT_FXML;
    } else if (strcmp(extension, "proto") == 0) {
        detection.isSupportedFormat = true;
        detection.format = RCN_TEXT_PROTOBUF;
    } else if (strcmp(extension, "json") == 0) {
        detection.isSupportedFormat = true;
        detection.format = RCN_TEXT_JSON;
    } else if (strcmp(extension, "css") == 0) {
        detection.isSupportedFormat = true;
        detection.format = RCN_TEXT_CSS;
    } else if (strcmp(extension, "html") == 0) {
        detection.isSupportedFormat = true;
        detection.format = RCN_TEXT_HTML;
    } else if (strcmp(extension, "sql") == 0) {
        detection.isSupportedFormat = true;
        detection.format = RCN_TEXT_SQL;
    } else if (strcmp(extension, "cmake") == 0
        || strcmp(file->name, "CMakeLists.txt") == 0) {
        detection.isSupportedFormat = true;
        detection.format = RCN_TEXT_CMAKE;
    } else if (strcmp(extension, "mk") == 0
        || strcmp(file->name, "Makefile") == 0
        || strcmp(file->name, "makefile") == 0
        || strcmp(file->name, "GNUmakefile") == 0
        || strcmp(file->name, "GNUMakefile") == 0) {
        detection.isSupportedFormat = true;
        detection.format = RCN_TEXT_MAKE;
    } else if (strcmp(extension, "yaml") == 0
        || strcmp(extension, "yml") == 0) {
        detection.isSupportedFormat = true;
        detection.format = RCN_TEXT_YAML;
    } else if (strcmp(extension, "s") == 0
        || strcmp(extension, "S") == 0
        || strcmp(extension, "asm") == 0) {
        detection.isSupportedFormat = true;
        detection.format = RCN_LANG_ASSEMBLY;
    } else if (strcmp(extension, "bat") == 0
        || strcmp(extension, "cmd") == 0) {
        detection.isSupportedFormat = true;
        detection.format = RCN_LANG_BATCH;
    } else if (strcmp(extension, "R") == 0
        || strcmp(extension, "r") == 0) {
        detection.isSupportedFormat = true;
        detection.format = RCN_LANG_R;
    } else if (strcmp(extension, "txt") == 0) {
        detection.isSupportedFormat = true;
        detection.format = RCN_TEXT_UNFORMATTED;
    } else if (strcmp(extension, "cpp") == 0
        || strcmp(extension, "cc") == 0
        || strcmp(extension, "cxx") == 0
        || strcmp(extension, "c++") == 0
        || strcmp(extension, "hpp") == 0
        || strcmp(extension, "hxx") == 0
        || strcmp(extension, "cppm") == 0
        || strcmp(extension, "ccm") == 0
        || strcmp(extension, "cxxm") == 0
        || strcmp(extension, "c++m") == 0
        || strcmp(extension, "ixx") == 0) {
        detection.isSupportedFormat = true;
        detection.format = RCN_LANG_CPP;
    } else if (strcmp(extension, "cu") == 0
        || strcmp(extension, "cuh") == 0) {
        detection.isSupportedFormat = true;
        detection.format = RCN_LANG_CUDA;
    }

    return detection;
}
// NOLINTEND(readability-function-cognitive-complexity)
