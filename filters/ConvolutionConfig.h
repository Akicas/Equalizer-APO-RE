#pragma once

#include <string>
#include <cwctype>

enum class ConvolutionMode { Auto, TrueStereo, Direct };
enum class TrueStereoLayout { LL_LR_RL_RR, LL_RL_LR_RR };

struct ConvolutionConfig
{
	std::wstring path;
	ConvolutionMode mode = ConvolutionMode::Auto;
	TrueStereoLayout layout = TrueStereoLayout::LL_LR_RL_RR;

	static ConvolutionConfig parse(std::wstring text)
	{
		auto first = text.find_first_not_of(L" \t\r\n");
		if (first == std::wstring::npos)
			return {};
		auto last = text.find_last_not_of(L" \t\r\n");
		text = text.substr(first, last - first + 1);
		if (text.size() >= 2 && text.front() == L'"' && text.back() == L'"')
			return {text.substr(1, text.size() - 2)};
		ConvolutionConfig result;
		// Only commit a recognized option prefix once File= terminates it.
		for (size_t start = 0; start < text.size();)
		{
			auto end = text.find_first_of(L" \t", start);
			auto token = text.substr(start, end - start);
			for (auto& c : token)
				c = std::towlower(c);
			if (token.compare(0, 5, L"file=") == 0)
			{
				result.path = text.substr(start + 5);
				if (result.path.size() >= 2 && result.path.front() == L'"' && result.path.back() == L'"')
					result.path = result.path.substr(1, result.path.size() - 2);
				return result;
			}
			if (token == L"mode=direct")
				result.mode = ConvolutionMode::Direct;
			else if (token == L"mode=truestereo")
				result.mode = ConvolutionMode::TrueStereo;
			else if (token == L"mode=auto")
				result.mode = ConvolutionMode::Auto;
			else if (token == L"layout=ll_rl_lr_rr")
				result.layout = TrueStereoLayout::LL_RL_LR_RR;
			else if (token == L"layout=ll_lr_rl_rr")
				result.layout = TrueStereoLayout::LL_LR_RL_RR;
			else
				break;
			if (end == std::wstring::npos)
				break;
			start = text.find_first_not_of(L" \t", end);
		}
		return {text};
	}

	std::wstring serialize() const
	{
		if (mode == ConvolutionMode::Auto && layout == TrueStereoLayout::LL_LR_RL_RR)
			return path;
		std::wstring value = L"Mode=";
		value += mode == ConvolutionMode::Auto ? L"Auto" :
			mode == ConvolutionMode::Direct ? L"Direct" : L"TrueStereo";
		value += layout == TrueStereoLayout::LL_LR_RL_RR ? L" Layout=LL_LR_RL_RR" : L" Layout=LL_RL_LR_RR";
		return value + L" File=\"" + path + L"\"";
	}
};
