#include "builtins.hpp"

class PrintMember {
	const StructLiteral::Member* member;
public:
	PrintMember(const StructLiteral::Member* member): member(member) {}
	PrintMember(const StructLiteral::Member& member): member(&member) {}
	void print(printer::Context& context) const;
};

class PrintValue {
	const Expression* expression;
	static StringView get_name(const Call* call) {
		const EntityReference* entity_reference = as<EntityReference>(call->get_expression());
		if (entity_reference == nullptr) {
			return StringView();
		}
		if (SignatureEntity* signature_entity = get_signature_entity(entity_reference->get_entity())) {
			return signature_entity->get_name();
		}
		return StringView();
	}
public:
	PrintValue(const Expression* expression): expression(expression) {}
	void print(printer::Context& context) const {
		using namespace printer;
		if (auto* e = as<IntLiteral>(expression)) {
			print_impl(number(e->get_value()), context);
		}
		else if (auto* e = as<StringLiteral>(expression)) {
			print_impl(format("\"%\"", e->get_string()), context);
		}
		else if (auto* e = as<TupleLiteral>(expression)) {
			print_impl(format("[%]", comma_separated<PrintValue>(e->get_elements())), context);
		}
		else if (auto* e = as<StructLiteral>(expression)) {
			print_impl(format("{%}", comma_separated<PrintMember>(e->get_members())), context);
		}
		else if (auto* e = as<EnumLiteral>(expression)) {
			print_impl(format("<enum literal>"), context);
		}
		else if (auto* e = as<FunctionLiteral>(expression)) {
			if (e->get_arguments().empty()) {
				print_impl(format("<function \"%\">", e->get_name()), context);
			}
			else {
				print_impl(format("<function \"%\" with arguments (%)>", e->get_name(), comma_separated<PrintValue>(e->get_arguments())), context);
			}
		}
		else if (auto* e = as<EnumConstructor>(expression)) {
			print_impl(format("<enum constructor>"), context);
		}
		else if (auto* e = as<Call>(expression)) {
			print_impl(format("%(%)", get_name(e), comma_separated<PrintValue>(e->get_arguments())), context);
		}
		else {
			print_impl("undefined", context);
		}
	}
};

void PrintMember::print(printer::Context& context) const {
	using namespace printer;
	print_impl(format("%: %", member->get_name(), PrintValue(member->get_expression())), context);
}

static std::string concatenate(const StringView& left, const StringView& right) {
	std::string result;
	result.reserve(left.size() + right.size());
	result.append(left.data(), left.size());
	result.append(right.data(), right.size());
	return result;
}

Reference<Expression> evaluate_builtin_function(BuiltinFunction* function, std::vector<Reference<Expression>>&& arguments) {
	const StringView name = function->get_name();
	if (name == "__builtin_joy_int_add") {
		if (arguments.size() != 2) {
			return Reference<Expression>();
		}
		IntLiteral* left = as<IntLiteral>(arguments[0]);
		IntLiteral* right = as<IntLiteral>(arguments[1]);
		if (left == nullptr || right == nullptr) {
			return Reference<Expression>();
		}
		return new IntLiteral(left->get_value() + right->get_value());
	}
	else if (name == "__builtin_joy_int_subtract") {
		if (arguments.size() != 2) {
			return Reference<Expression>();
		}
		IntLiteral* left = as<IntLiteral>(arguments[0]);
		IntLiteral* right = as<IntLiteral>(arguments[1]);
		if (left == nullptr || right == nullptr) {
			return Reference<Expression>();
		}
		return new IntLiteral(left->get_value() - right->get_value());
	}
	else if (name == "__builtin_joy_int_multiply") {
		if (arguments.size() != 2) {
			return Reference<Expression>();
		}
		IntLiteral* left = as<IntLiteral>(arguments[0]);
		IntLiteral* right = as<IntLiteral>(arguments[1]);
		if (left == nullptr || right == nullptr) {
			return Reference<Expression>();
		}
		return new IntLiteral(left->get_value() * right->get_value());
	}
	else if (name == "__builtin_joy_int_divide") {
		if (arguments.size() != 2) {
			return Reference<Expression>();
		}
		IntLiteral* left = as<IntLiteral>(arguments[0]);
		IntLiteral* right = as<IntLiteral>(arguments[1]);
		if (left == nullptr || right == nullptr) {
			return Reference<Expression>();
		}
		return new IntLiteral(left->get_value() / right->get_value());
	}
	else if (name == "__builtin_joy_int_remainder") {
		if (arguments.size() != 2) {
			return Reference<Expression>();
		}
		IntLiteral* left = as<IntLiteral>(arguments[0]);
		IntLiteral* right = as<IntLiteral>(arguments[1]);
		if (left == nullptr || right == nullptr) {
			return Reference<Expression>();
		}
		return new IntLiteral(left->get_value() % right->get_value());
	}
	else if (name == "__builtin_joy_int_equal") {
		if (arguments.size() != 2) {
			return Reference<Expression>();
		}
		IntLiteral* left = as<IntLiteral>(arguments[0]);
		IntLiteral* right = as<IntLiteral>(arguments[1]);
		if (left == nullptr || right == nullptr) {
			return Reference<Expression>();
		}
		return new IntLiteral(left->get_value() == right->get_value());
	}
	else if (name == "__builtin_joy_int_not_equal") {
		if (arguments.size() != 2) {
			return Reference<Expression>();
		}
		IntLiteral* left = as<IntLiteral>(arguments[0]);
		IntLiteral* right = as<IntLiteral>(arguments[1]);
		if (left == nullptr || right == nullptr) {
			return Reference<Expression>();
		}
		return new IntLiteral(left->get_value() != right->get_value());
	}
	else if (name == "__builtin_joy_int_less_than") {
		if (arguments.size() != 2) {
			return Reference<Expression>();
		}
		IntLiteral* left = as<IntLiteral>(arguments[0]);
		IntLiteral* right = as<IntLiteral>(arguments[1]);
		if (left == nullptr || right == nullptr) {
			return Reference<Expression>();
		}
		return new IntLiteral(left->get_value() < right->get_value());
	}
	else if (name == "__builtin_joy_int_less_than_or_equal") {
		if (arguments.size() != 2) {
			return Reference<Expression>();
		}
		IntLiteral* left = as<IntLiteral>(arguments[0]);
		IntLiteral* right = as<IntLiteral>(arguments[1]);
		if (left == nullptr || right == nullptr) {
			return Reference<Expression>();
		}
		return new IntLiteral(left->get_value() <= right->get_value());
	}
	else if (name == "__builtin_joy_string_length") {
		if (arguments.size() != 1) {
			return Reference<Expression>();
		}
		StringLiteral* string = as<StringLiteral>(arguments[0]);
		if (string == nullptr) {
			return Reference<Expression>();
		}
		return new IntLiteral(string->get_string().size());
	}
	else if (name == "__builtin_joy_string_push") {
		if (arguments.size() != 2) {
			return Reference<Expression>();
		}
		StringLiteral* left = as<StringLiteral>(arguments[0]);
		IntLiteral* right = as<IntLiteral>(arguments[1]);
		if (left == nullptr || right == nullptr) {
			return Reference<Expression>();
		}
		std::string result = left->get_string().to_string();
		result.push_back(right->get_value());
		return new StringLiteral(std::move(result));
	}
	else if (name == "__builtin_joy_string_concatenate") {
		if (arguments.size() != 2) {
			return Reference<Expression>();
		}
		StringLiteral* left = as<StringLiteral>(arguments[0]);
		StringLiteral* right = as<StringLiteral>(arguments[1]);
		if (left == nullptr || right == nullptr) {
			return Reference<Expression>();
		}
		return new StringLiteral(concatenate(left->get_string(), right->get_string()));
	}
	else if (name == "__builtin_joy_string_equal") {
		if (arguments.size() != 2) {
			return Reference<Expression>();
		}
		StringLiteral* left = as<StringLiteral>(arguments[0]);
		StringLiteral* right = as<StringLiteral>(arguments[1]);
		if (left == nullptr || right == nullptr) {
			return Reference<Expression>();
		}
		return new IntLiteral(left->get_string() == right->get_string());
	}
	else if (name == "__builtin_joy_putchar") {
		if (arguments.size() != 1) {
			return Reference<Expression>();
		}
		IntLiteral* argument = as<IntLiteral>(arguments[0]);
		if (argument == nullptr) {
			return Reference<Expression>();
		}
		const char c = argument->get_value();
		BufferedOutput& output = StandardOutput::get();
		output.write(c);
		if (c == '\n') {
			output.flush();
		}
		return new TupleLiteral();
	}
	else if (name == "__builtin_joy_debug_print") {
		println(print_separated<PrintValue>(arguments.begin(), arguments.end(), ' '));
		return new TupleLiteral();
	}
	return Reference<Expression>();
}
