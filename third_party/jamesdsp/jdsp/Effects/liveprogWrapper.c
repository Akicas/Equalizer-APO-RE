// Equalizer APO RE supplies the host mutex callbacks in JamesFilter.cpp.
#include <math.h>
#include "../jdsp_header.h"
// Common functions defined in @init can run in @sample. Validate both
// sections to exclude allocating, blocking and dynamic compiler extensions.
static const char *validateAudioFunction(const char *name, void *user)
{
    static const char *const allowed[] = {
        "sin", "cos", "tan", "sqrt", "asin", "acos", "atan", "atan2",
        "sinh", "cosh", "tanh", "asinh", "acosh", "atanh", "log", "log10",
        "hypot", "pow", "exp", "abs", "sqr", "min", "max", "sign", "round",
        "floor", "ceil", "invsqrt", "invsqrtFast", "loop", "while", "megabuf",
        "__denormal_likely", "__denormal_unlikely"
    };
    for (size_t i = 0; i < sizeof(allowed) / sizeof(*allowed); ++i)
        if (!_stricmp(name, allowed[i]))
            return NULL;
    return "Unavailable in real-time audio";
}
void LiveProgConstructor(JamesDSPLib *jdsp)
{
	LiveProg *pg = &jdsp->eel;
    pg->active = 1;
	pg->compileSucessfully = 0;
	pg->codehandleInit = 0;
	pg->codehandleProcess = 0;
	pg->vm = NSEEL_VM_alloc();
	if (!pg->vm) return;
	NSEEL_VM_SetFunctionValidator(pg->vm, validateAudioFunction, NULL); // create virtual machine
	pg->vmFs = NSEEL_VM_regvar(pg->vm, "srate");
	*pg->vmFs = jdsp->fs;
	pg->input1 = NSEEL_VM_regvar(pg->vm, "spl0");
	pg->input2 = NSEEL_VM_regvar(pg->vm, "spl1");
}
void LiveProgDestructor(JamesDSPLib *jdsp)
{
	if (jdsp->eel.vm)
	{
		NSEEL_code_free(jdsp->eel.codehandleInit);
		NSEEL_code_free(jdsp->eel.codehandleProcess);
		NSEEL_VM_free(jdsp->eel.vm);
	}
}
void LiveProgEnable(JamesDSPLib *jdsp)
{
	*jdsp->eel.vmFs = jdsp->fs;
	jdsp->liveprogEnabled = 1;
}
void LiveProgDisable(JamesDSPLib *jdsp)
{
	jdsp->liveprogEnabled = 0;
}
int LiveProgLoadCode(JamesDSPLib *jdsp, char *codeTextInit, char *codeTextProcess)
{
	LiveProg *pg = &jdsp->eel;
	pg->compileSucessfully = 0;
	compileContext *ctx = (compileContext*)pg->vm;
	NSEEL_VM_freevars(pg->vm);
	NSEEL_init_memRegion(pg->vm);
	memset(ctx->ram_state, 0, sizeof(ctx->ram_state));
	pg->vmFs = NSEEL_VM_regvar(pg->vm, "srate");
	*pg->vmFs = jdsp->fs;
	pg->input1 = NSEEL_VM_regvar(pg->vm, "spl0");
	pg->input2 = NSEEL_VM_regvar(pg->vm, "spl1");
	if (pg->codehandleInit)
	{
		NSEEL_code_free(pg->codehandleInit);
		pg->codehandleInit = 0;
	}
	if (pg->codehandleProcess)
	{
		NSEEL_code_free(pg->codehandleProcess);
		pg->codehandleProcess = 0;
	}
	ctx->functions_common = 0;
	pg->codehandleInit = NSEEL_code_compile_ex(pg->vm, codeTextInit, 0, 1);
	if (!pg->codehandleInit)
	{
		pg->compileSucessfully = 0;
		return -1;
	}
	int32_t initBudget = 4000000;
	if (NSEEL_code_execute_budget(pg->codehandleInit, &initBudget))
	{
		pg->compileSucessfully = 0;
		return -4;
	}
	pg->codehandleProcess = NSEEL_code_compile(pg->vm, codeTextProcess, 0);
	if (pg->codehandleInit && pg->codehandleProcess)
	{
		if (pg->codehandleProcess)
			pg->compileSucessfully = 1;
		else
			pg->compileSucessfully = 0;
	}
	else
	{
		pg->compileSucessfully = 0;
		return -3;
	}
	return 1;
}
const char* checkErrorCode(int errCode)
{
	switch (errCode)
	{
	case 0:
		return "@init section not found";
	case -1:
		return "Syntax error at @init section";
	case -2:
		return "@sample section not found";
	case -4:
		return "Execution budget exceeded at @init section";
	case -3:
		return "Syntax error at @sample section";
	default:
		return "No syntax errors detected";
	}
}
int LiveProgStringParser(JamesDSPLib *jdsp, char *eelCode)
{
	if (!jdsp->eel.vm) return -1;
	jdsp_lock(jdsp);
	long long strLen = (long long)strlen(eelCode);
	const char *initSegment = strstr(eelCode, "@init");
	if (!initSegment)
	{
		jdsp_unlock(jdsp);
		return 0;
	}
	const char *sample = strstr(eelCode, "@sample");
	if (!sample)
	{
		jdsp_unlock(jdsp);
		return -2;
	}
	char *codeTextInit = calloc(strLen + 1, 1);
	char *codeTextProcess = calloc(strLen + 1, 1);
	int errorMsg = -1;
	if (codeTextInit && codeTextProcess)
	{
		const char *end = eelCode + strLen;
		const char *initEnd = initSegment < sample ? sample : end;
		const char *sampleEnd = sample < initSegment ? initSegment : end;
		const char *init = initSegment + 5;
		const char *process = sample + 7;
		while (init < initEnd && *init++ != '\n') {}
		while (process < sampleEnd && *process++ != '\n') {}
		memcpy(codeTextInit, init, initEnd - init);
		memcpy(codeTextProcess, process, sampleEnd - process);
		errorMsg = LiveProgLoadCode(jdsp, codeTextInit, codeTextProcess);
	}
	free(codeTextInit);
	free(codeTextProcess);
	jdsp_unlock(jdsp);
	return errorMsg;
}
void LiveProgProcess(JamesDSPLib *jdsp, size_t n)
{
	int32_t budget = n > INT32_MAX / 2048 ? INT32_MAX / 2 : (int32_t)n * 1024;
	if (budget < 32768) budget = 32768;
	LiveProgProcessBudget(jdsp, n, &budget);
}
int LiveProgProcessBudget(JamesDSPLib *jdsp, size_t n, int32_t *budget)
{
	LiveProg *eel = &jdsp->eel;
    if (eel->compileSucessfully && eel->active)
	{
		for (size_t i = 0; i < n; i++)
		{
			*eel->input1 = jdsp->tmpBuffer[0][i];
			*eel->input2 = jdsp->tmpBuffer[1][i];
			if (NSEEL_code_execute_budget(eel->codehandleProcess, budget))
				return 1;
			    // Prevent broken scripts (returning NaN or inf) causing permanent audio loss
			    if(isinf((float)*eel->input1) || isnan((float)*eel->input1))
				jdsp->tmpBuffer[0][i] = 0;
			    else
				jdsp->tmpBuffer[0][i] = (float)*eel->input1;
		
			    if(isinf((float)*eel->input2) || isnan((float)*eel->input2))
				jdsp->tmpBuffer[1][i] = 0;
			    else
				jdsp->tmpBuffer[1][i] = (float)*eel->input2;
		}
	}
	return 0;
}
