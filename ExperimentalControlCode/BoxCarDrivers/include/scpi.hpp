

#ifndef SCPI_HPP
#define SCPI_HPP

#include <cstddef>
#include <cstdint>
#include "uart.hpp"

namespace esp32::hal {

class ScpiParser
{
public:
	// Handler signature: receives argument string (nullptr if none) and returns true on success
	using CommandHandler = bool (*)(const char* arg);

	struct CommandEntry
	{
		const char*    pattern;	// Canonical uppercase pattern, e.g. "*IDN?", ":GATE:WID", ":GATE:WID?"
		CommandHandler handler;
	};

private:
	static constexpr size_t MAX_LINE_LEN   = 128;
	static constexpr size_t ERR_QUEUE_SIZE = 8;

	struct ErrorItem
	{
		int16_t     code;
		const char* message;
	};

	const CommandEntry* commands_;
	size_t              command_count_;

	ErrorItem err_queue_[ERR_QUEUE_SIZE] = {};
	size_t    err_head_  = 0;
	size_t    err_tail_  = 0;
	size_t    err_count_ = 0;

	bool      first_response_on_line_ = true;

	static char to_upper(char c)
	{
		return (c >= 'a' && c <= 'z') ? static_cast<char>(c - ('a' - 'A')) : c;
	}

	static bool is_space(char c)
	{
		return c == ' ' || c == '\t' || c == '\r' || c == '\n';
	}

	// Compare incoming SCPI header (e.g. "GATE:WIDTH?" or ":gate:wid?") against canonical short pattern (e.g. ":GATE:WID?")
	// Matches each colon-separated node if the token matches the canonical node prefix (up to full word)
	static bool match_header(const char* token, const char* pattern)
	{
		// Allow optional leading ':' on hierarchical commands
		if (*token == ':')
		{
			++token;
		}
		if (*pattern == ':')
		{
			++pattern;
		}

		// Handle IEEE 488.2 '*' commands strictly
		if (*pattern == '*' || *token == '*')
		{
			while (*token && *pattern)
			{
				if (to_upper(*token++) != to_upper(*pattern++))
				{
					return false;
				}
			}
			return (*token == '\0' && *pattern == '\0');
		}

		// Check trailing '?' query marker symmetry
		size_t tok_len = 0;
		while (token[tok_len] != '\0')
		{
			++tok_len;
		}
		size_t pat_len = 0;
		while (pattern[pat_len] != '\0')
		{
			++pat_len;
		}

		bool tok_query = (tok_len > 0 && token[tok_len - 1] == '?');
		bool pat_query = (pat_len > 0 && pattern[pat_len - 1] == '?');
		if (tok_query != pat_query)
		{
			return false;
		}
		if (tok_query)
		{
			--tok_len;
		}
		if (pat_query)
		{
			--pat_len;
		}

		// Compare node-by-node separated by ':'
		size_t ti = 0;
		size_t pi = 0;
		while (ti < tok_len && pi < pat_len)
		{
			// Extract node bounds
			size_t t_end = ti;
			while (t_end < tok_len && token[t_end] != ':')
			{
				++t_end;
			}
			size_t p_end = pi;
			while (p_end < pat_len && pattern[p_end] != ':')
			{
				++p_end;
			}

			size_t t_node_len = t_end - ti;
			size_t p_node_len = p_end - pi;

			// Incoming node must be at least as long as the canonical short mnemonic
			if (t_node_len < p_node_len)
			{
				return false;
			}

			// Canonical short mnemonic characters must match prefix of incoming node
			for (size_t k = 0; k < p_node_len; ++k)
			{
				if (to_upper(token[ti + k]) != to_upper(pattern[pi + k]))
				{
					return false;
				}
			}

			// Remaining characters in long-form incoming node must be alphabetic
			for (size_t k = p_node_len; k < t_node_len; ++k)
			{
				char c = to_upper(token[ti + k]);
				if (c < 'A' || c > 'Z')
				{
					return false;
				}
			}

			ti = t_end;
			pi = p_end;

			if (ti < tok_len && token[ti] == ':')
			{
				++ti;
			}
			if (pi < pat_len && pattern[pi] == ':')
			{
				++pi;
			}

			// Both must reach end together
			if ((ti == tok_len) != (pi == pat_len))
			{
				return false;
			}
		}

		return (ti == tok_len && pi == pat_len);
	}

	void execute_single(char* segment)
	{
		// Trim leading whitespace
		while (is_space(*segment))
		{
			++segment;
		}
		if (*segment == '\0')
		{
			return;
		}

		// Split into header and optional argument at first whitespace
		char* p = segment;
		while (*p != '\0' && !is_space(*p))
		{
			++p;
		}

		const char* arg = nullptr;
		if (*p != '\0')
		{
			*p = '\0';
			++p;
			while (is_space(*p))
			{
				++p;
			}
			// Trim trailing whitespace on argument
			char* end = p;
			while (*end != '\0')
			{
				++end;
			}
			while (end > p && is_space(*(end - 1)))
			{
				--end;
				*end = '\0';
			}
			if (*p != '\0')
			{
				arg = p;
			}
		}

		// Built-in SCPI error query: :SYST:ERR?
		if (match_header(segment, ":SYST:ERR?"))
		{
			if (arg != nullptr)
			{
				push_error(-108, "Parameter not allowed");
				return;
			}
			ErrorItem err = pop_error();
			begin_response();
			Uart0::write_i32(err.code);
			Uart0::write(",\"");
			Uart0::write(err.message);
			Uart0::write("\"");
			return;
		}

		// Built-in IEEE 488.2 Clear Status: *CLS
		if (match_header(segment, "*CLS"))
		{
			clear_errors();
			return;
		}

		// Look up user command table
		for (size_t i = 0; i < command_count_; ++i)
		{
			if (match_header(segment, commands_[i].pattern))
			{
				if (!commands_[i].handler(arg))
				{
					push_error(-200, "Execution error");
				}
				return;
			}
		}

		push_error(-113, "Undefined header");
	}

public:
	constexpr ScpiParser(const CommandEntry* commands, size_t count)
		: commands_(commands), command_count_(count)
	{
	}

	// Process one complete SCPI line (supports ';' command chaining)
	void process_line(char* line)
	{
		first_response_on_line_ = true;

		char* cursor = line;
		while (*cursor != '\0')
		{
			char* semi = cursor;
			while (*semi != '\0' && *semi != ';')
			{
				++semi;
			}

			char saved = *semi;
			*semi = '\0';
			execute_single(cursor);

			if (saved == '\0')
			{
				break;
			}
			cursor = semi + 1;
		}

		// Terminate line if any query generated output
		if (!first_response_on_line_)
		{
			Uart0::write_line("");
		}
	}

	// Call before writing a query response so chained queries format cleanly with ';'
	void begin_response()
	{
		if (!first_response_on_line_)
		{
			Uart0::write(";");
		}
		first_response_on_line_ = false;
	}

	void push_error(int16_t code, const char* message)
	{
		if (err_count_ >= ERR_QUEUE_SIZE)
		{
			err_queue_[(err_tail_ + ERR_QUEUE_SIZE - 1) % ERR_QUEUE_SIZE] = {-350, "Queue overflow"};
			return;
		}
		err_queue_[err_tail_] = {code, message};
		err_tail_ = (err_tail_ + 1) % ERR_QUEUE_SIZE;
		++err_count_;
	}

	ErrorItem pop_error()
	{
		if (err_count_ == 0)
		{
			return {0, "No error"};
		}
		ErrorItem item = err_queue_[err_head_];
		err_head_ = (err_head_ + 1) % ERR_QUEUE_SIZE;
		--err_count_;
		return item;
	}

	void clear_errors()
	{
		err_head_  = 0;
		err_tail_  = 0;
		err_count_ = 0;
	}

	// Parse unsigned integer parameter (e.g. "100")
	static bool parse_u32(const char* str, uint32_t& out)
	{
		if (!str || *str == '\0')
		{
			return false;
		}
		uint32_t val = 0;
		while (*str)
		{
			if (*str < '0' || *str > '9')
			{
				return false;
			}
			val = (val * 10U) + static_cast<uint32_t>(*str - '0');
			++str;
		}
		out = val;
		return true;
	}

	// Parse fixed-point decimal into scaled integer (e.g. "12.5" with scale=1000 -> 12500 ns)
	static bool parse_scaled_u32(const char* str, uint32_t scale, uint32_t& out)
	{
		if (!str || *str == '\0')
		{
			return false;
		}
		uint32_t int_part  = 0;
		uint32_t frac_part = 0;
		uint32_t frac_div  = 1;
		bool seen_digit    = false;

		while (*str && *str != '.')
		{
			if (*str < '0' || *str > '9')
			{
				return false;
			}
			int_part = (int_part * 10U) + static_cast<uint32_t>(*str - '0');
			seen_digit = true;
			++str;
		}

		if (*str == '.')
		{
			++str;
			while (*str)
			{
				if (*str < '0' || *str > '9')
				{
					return false;
				}
				if (frac_div < scale)
				{
					frac_part = (frac_part * 10U) + static_cast<uint32_t>(*str - '0');
					frac_div *= 10U;
				}
				seen_digit = true;
				++str;
			}
		}

		if (!seen_digit)
		{
			return false;
		}

		out = (int_part * scale) + ((frac_part * scale) / frac_div);
		return true;
	}
};

} // namespace esp32::hal

#endif
