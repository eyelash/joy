#include "passes.hpp"
#include <functional>
#include <set>
#include <map>

template <class Key, class T> class Map {
	std::map<Key, const T*> map;
public:
	void insert(const Key& key, const T* value) {
		map.emplace(key, value);
	}
	void insert(Key&& key, const T* value) {
		map.emplace(std::move(key), value);
	}
	const T* look_up(const Key& key) const {
		auto iterator = map.find(key);
		if (iterator != map.end()) {
			return iterator->second;
		}
		return nullptr;
	}
};

class VariableMap {
	VariableMap* parent;
	std::map<StringView, Reference<Expression>> map;
public:
	VariableMap(VariableMap* parent = nullptr): parent(parent) {}
	VariableMap* get_parent() const {
		return parent;
	}
	void set(const StringView& name, Reference<Expression>&& value) {
		if (value) {
			map[name] = std::move(value);
		}
	}
	bool update(const StringView& name, Reference<Expression>&& value) {
		auto iterator = map.find(name);
		if (iterator != map.end()) {
			iterator->second = std::move(value);
			return true;
		}
		if (parent) {
			return parent->update(name, std::move(value));
		}
		return false;
	}
	const Expression* look_up(const StringView& name) const {
		auto iterator = map.find(name);
		if (iterator != map.end()) {
			return iterator->second;
		}
		if (parent) {
			return parent->look_up(name);
		}
		return nullptr;
	}
};

template <class T> class FlatMap {
	using Entry = std::pair<StringView, const T*>;
	std::vector<Entry> entries;
	struct Compare {
		constexpr Compare() {}
		bool operator ()(const StringView& name, const Entry& entry) const {
			return name < entry.first;
		}
		bool operator ()(const Entry& entry, const StringView& name) const {
			return entry.first < name;
		}
	};
public:
	void add_entry(const StringView& name, const T* value) {
		entries.emplace_back(name, value);
	}
	void sort() {
		std::sort(entries.begin(), entries.end());
	}
	const T* look_up(const StringView& name) const {
		const auto pair = std::equal_range(entries.begin(), entries.end(), name, Compare());
		if (pair.second - pair.first == 1) {
			return pair.first->second;
		}
		return nullptr;
	}
};

class Copy {
public:
	static Reference<Expression> copy_expression_(const Expression* expression) {
		if (expression == nullptr) {
			return Reference<Expression>();
		}
		if (auto* e = as<IntLiteral>(expression)) {
			return new IntLiteral(e->get_value());
		}
		else if (auto* e = as<StringLiteral>(expression)) {
			return new StringLiteral(e->get_string().to_string());
		}
		else if (auto* e = as<TupleLiteral>(expression)) {
			return new TupleLiteral(copy_expressions(e->get_elements()));
		}
		else if (auto* e = as<StructLiteral>(expression)) {
			std::vector<StructLiteral::Member> new_members;
			for (const StructLiteral::Member& member: e->get_members()) {
				new_members.emplace_back(member.get_name().to_string(), copy_expression(member.get_expression()));
			}
			return new StructLiteral(copy_expression(e->get_type()), std::move(new_members));
		}
		else if (auto* e = as<EnumLiteral>(expression)) {
			return new EnumLiteral(copy_expression(e->get_type()), e->get_tag().to_string(), copy_expression(e->get_value()));
		}
		else if (auto* e = as<FunctionLiteral>(expression)) {
			return new FunctionLiteral(e->get_name().to_string(), copy_expressions(e->get_arguments()));
		}
		else if (auto* e = as<EnumConstructor>(expression)) {
			return new EnumConstructor(copy_expression(e->get_type()), e->get_tag().to_string());
		}
		else if (auto* e = as<Name>(expression)) {
			return new Name(e->get_name().to_string());
		}
		else if (auto* e = as<Variable>(expression)) {
			return new Variable(e->get_index());
		}
		else if (auto* e = as<Assignment>(expression)) {
			return new Assignment(copy_expression(e->get_left()), copy_expression(e->get_right()));
		}
		else if (auto* e = as<Spread>(expression)) {
			return new Spread(copy_expression(e->get_expression()));
		}
		else if (auto* e = as<Call>(expression)) {
			return new Call(copy_expression(e->get_expression()), copy_expressions(e->get_arguments()));
		}
		else if (auto* e = as<Accessor>(expression)) {
			return new Accessor(copy_expression(e->get_left()), copy_expression(e->get_right()));
		}
		else if (auto* e = as<EntityReference>(expression)) {
			return new EntityReference(e->get_entity());
		}
		return Reference<Expression>();
	}
	static Reference<Expression> copy_expression(const Expression* expression) {
		Reference<Expression> new_expression = copy_expression_(expression);
		if (new_expression) {
			new_expression->set_location(expression->get_location());
		}
		return new_expression;
	}
	static std::vector<Reference<Expression>> copy_expressions(const std::vector<Reference<Expression>>& expressions) {
		std::vector<Reference<Expression>> new_expressions;
		for (const Expression* expression: expressions) {
			new_expressions.push_back(copy_expression(expression));
		}
		return new_expressions;
	}
	static Block copy_block(const Block* block) {
		std::vector<Reference<Statement>> statements;
		for (const Statement* statement: block->get_statements()) {
			statements.push_back(copy_statement(statement));
		}
		return Block(std::move(statements));
	}
	static Reference<Statement> copy_statement_(const Statement* statement) {
		if (auto* s = as<BlockStatement>(statement)) {
			return new BlockStatement(copy_block(s->get_block()));
		}
		else if (auto* s = as<LetStatement>(statement)) {
			return new LetStatement(copy_expression(s->get_variable()), copy_expression(s->get_type()), copy_expression(s->get_expression()));
		}
		else if (auto* s = as<IfStatement>(statement)) {
			Reference<Expression> condition = copy_expression(s->get_condition());
			Block then_block = copy_block(s->get_then_block());
			Block else_block = copy_block(s->get_else_block());
			return new IfStatement(std::move(condition), std::move(then_block), std::move(else_block));
		}
		else if (auto* s = as<SwitchStatement>(statement)) {
			std::vector<SwitchStatement::Case> cases;
			for (const SwitchStatement::Case& c: s->get_cases()) {
				cases.emplace_back(c.get_name().to_string(), copy_block(c.get_block()));
			}
			return new SwitchStatement(copy_expression(s->get_expression()), std::move(cases));
		}
		else if (auto* s = as<WhileStatement>(statement)) {
			Reference<Expression> condition = copy_expression(s->get_condition());
			Block block = copy_block(s->get_block());
			return new WhileStatement(std::move(condition), std::move(block));
		}
		else if (auto* s = as<ForStatement>(statement)) {
			return new ForStatement(s->get_variable().to_string(), copy_expression(s->get_expression()), copy_block(s->get_block()));
		}
		else if (auto* s = as<ReturnStatement>(statement)) {
			Reference<Expression> expression = copy_expression(s->get_expression());
			return new ReturnStatement(std::move(expression));
		}
		else if (auto* s = as<BreakStatement>(statement)) {
			return new BreakStatement();
		}
		else if (auto* s = as<ContinueStatement>(statement)) {
			return new ContinueStatement();
		}
		else if (auto* s = as<ExpressionStatement>(statement)) {
			return new ExpressionStatement(copy_expression(s->get_expression()));
		}
		return Reference<Statement>();
	}
	static Reference<Statement> copy_statement(const Statement* statement) {
		Reference<Statement> new_statement = copy_statement_(statement);
		if (new_statement) {
			new_statement->set_location(statement->get_location());
		}
		return new_statement;
	}
};

static SignatureEntity* get_signature_entity(Entity* entity) {
	if (BuiltinFunction* function = as<BuiltinFunction>(entity)) {
		return function;
	}
	else if (Function* function = as<Function>(entity)) {
		return function;
	}
	else if (BuiltinType* type = as<BuiltinType>(entity)) {
		return type;
	}
	else if (Structure* structure = as<Structure>(entity)) {
		return structure;
	}
	else if (Enumeration* enumeration = as<Enumeration>(entity)) {
		return enumeration;
	}
	return nullptr;
}

class Desugaring {
	Program* program;
	void run(Block* block) {
		std::vector<Reference<Statement>>& statements = block->get_statements();
		for (std::size_t i = 0; i < statements.size(); ++i) {
			Statement* statement = statements[i];
			if (auto* s = as<BlockStatement>(statement)) {
				run(s->get_block());
			}
			else if (auto* s = as<IfStatement>(statement)) {
				run(s->get_then_block());
				run(s->get_else_block());
			}
			else if (auto* s = as<SwitchStatement>(statement)) {
				for (SwitchStatement::Case& c: s->get_cases()) {
					run(c.get_block());
				}
			}
			else if (auto* s = as<WhileStatement>(statement)) {
				run(s->get_block());
			}
			else if (auto* s = as<ForStatement>(statement)) {
				run(&s->get_block());
				statements[i] = new BlockStatement(Block(make_vector<Reference<Statement>>(
					new LetStatement("__iterable", std::move(s->get_expression())),
					new LetStatement("__iterator", new Call("get_iterator", make_vector<Reference<Expression>>(new Name("__iterable")))),
					new WhileStatement(new IntLiteral(1), Block(make_vector<Reference<Statement>>(
						new LetStatement("__value", new Call("get_next", make_vector<Reference<Expression>>(new Name("__iterable"), new Name("__iterator")))),
						new SwitchStatement(new Name("__value"), make_vector<SwitchStatement::Case>(
							SwitchStatement::Case("none", Block(new BreakStatement())),
							SwitchStatement::Case("some", Block(make_vector<Reference<Statement>>(
								new LetStatement(s->get_variable().to_string(), new Accessor(new Name("__value"), new IntLiteral(0))),
								new BlockStatement(std::move(s->get_block())),
								new ExpressionStatement(new Assignment(new Name("__iterator"), new Accessor(new Name("__value"), new IntLiteral(1)))),
								new ContinueStatement()
							)))
						)),
						new BreakStatement()
					)))
				)));
			}
		}
	}
public:
	Desugaring(Program* program): program(program) {}
	void run() {
		for (Entity* entity: program->get_entities()) {
			if (Function* function = as<Function>(entity)) {
				run(function->get_block());
			}
		}
	}
};

void desugaring(Program* program) {
	Desugaring(program).run();
}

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

class Pass1 {
	enum class Result {
		OK,
		RETURN,
		BREAK,
		CONTINUE
	};
	Program* program;
	Diagnostics& diagnostics;
	VariableMap* variables = nullptr;
	Entity* current_entity = nullptr;
	Reference<Expression> return_value;
	static StringView get_name(const Expression* expression) {
		const Name* name = as<Name>(expression);
		if (name == nullptr) {
			return StringView();
		}
		return name->get_name();
	}
	static const std::int32_t* get_constant_int(const Expression* expression) {
		const IntLiteral* int_literal = as<IntLiteral>(expression);
		if (int_literal == nullptr) {
			return nullptr;
		}
		return &int_literal->get_value();
	}
	static StringView get_constant_string(const Expression* expression) {
		const StringLiteral* string = as<StringLiteral>(expression);
		if (string == nullptr) {
			return StringView();
		}
		return string->get_string();
	}
	static Entity* get_entity(const Expression* expression) {
		const EntityReference* entity_reference = as<EntityReference>(expression);
		if (entity_reference == nullptr) {
			return nullptr;
		}
		return entity_reference->get_entity();
	}
	static Reference<Expression> copy_value(const Expression* expression) {
		if (auto* e = as<IntLiteral>(expression)) {
			return new IntLiteral(e->get_value());
		}
		else if (auto* e = as<StringLiteral>(expression)) {
			return new StringLiteral(e->get_string().to_string());
		}
		else if (auto* e = as<TupleLiteral>(expression)) {
			std::vector<Reference<Expression>> elements;
			for (const Expression* element: e->get_elements()) {
				elements.push_back(copy_value(element));
			}
			return new TupleLiteral(std::move(elements));
		}
		else if (auto* e = as<StructLiteral>(expression)) {
			std::vector<StructLiteral::Member> members;
			for (const StructLiteral::Member& member: e->get_members()) {
				members.emplace_back(member.get_name().to_string(), copy_value(member.get_expression()));
			}
			return new StructLiteral(copy_value(e->get_type()), std::move(members));
		}
		else if (auto* e = as<EnumLiteral>(expression)) {
			return new EnumLiteral(copy_value(e->get_type()), e->get_tag().to_string(), copy_value(e->get_value()));
		}
		else if (auto* e = as<FunctionLiteral>(expression)) {
			std::vector<Reference<Expression>> arguments;
			for (const Expression* argument: e->get_arguments()) {
				arguments.push_back(copy_value(argument));
			}
			return new FunctionLiteral(e->get_name().to_string(), std::move(arguments));
		}
		else if (auto* e = as<EnumConstructor>(expression)) {
			return new EnumConstructor(copy_value(e->get_type()), e->get_tag().to_string());
		}
		else if (auto* e = as<Call>(expression)) {
			Reference<Expression> expression = new EntityReference(get_entity(e->get_expression()));
			std::vector<Reference<Expression>> arguments;
			for (const Expression* argument: e->get_arguments()) {
				arguments.push_back(copy_value(argument));
			}
			return new Call(std::move(expression), std::move(arguments));
		}
		return Reference<Expression>();
	}
	static bool is_truthy(const Expression* expression) {
		if (auto* e = as<IntLiteral>(expression)) {
			return e->get_value() != 0;
		}
		return false;
	}
	static SourceLocation get_location(const Expression* expression) {
		if (expression == nullptr) {
			return SourceLocation();
		}
		return expression->get_location();
	}
	const char* get_current_path() {
		if (current_entity == nullptr) {
			return nullptr;
		}
		return current_entity->get_path();
	}
	template <class... T> void add_error(const Expression* expression, const char* s, T... t) {
		diagnostics.add_error(get_current_path(), get_location(expression), printer::format(s, t...));
	}
	template <class... T> void add_error(const char* s, T... t) {
		diagnostics.add_error(printer::format(s, t...));
	}
	Reference<Expression> get_type(const Expression* expression) {
		if (expression == nullptr) {
			return Reference<Expression>();
		}
		if (auto* e = as<IntLiteral>(expression)) {
			return evaluate_call("Int", {});
		}
		else if (auto* e = as<StringLiteral>(expression)) {
			return evaluate_call("String", {});
		}
		else if (auto* e = as<TupleLiteral>(expression)) {
			std::vector<Reference<Expression>> element_types;
			for (const Expression* element: e->get_elements()) {
				element_types.push_back(get_type(element));
			}
			return evaluate_call("Tuple", std::move(element_types));
		}
		else if (auto* e = as<StructLiteral>(expression)) {
			return copy_value(e->get_type());
		}
		else if (auto* e = as<EnumLiteral>(expression)) {
			return copy_value(e->get_type());
		}
		else if (auto* e = as<FunctionLiteral>(expression)) {
			std::vector<Reference<Expression>> arguments;
			arguments.push_back(new StringLiteral(e->get_name().to_string()));
			for (const Expression* argument: e->get_arguments()) {
				arguments.push_back(get_type(argument));
			}
			return evaluate_call("Function", std::move(arguments));
		}
		else if (auto* e = as<EnumConstructor>(expression)) {
			std::vector<Reference<Expression>> arguments;
			arguments.push_back(copy_value(e->get_type()));
			arguments.push_back(new StringLiteral(e->get_tag().to_string()));
			return evaluate_call("EnumConstructor", std::move(arguments));
		}
		else if (auto* e = as<Call>(expression)) {
			return evaluate_call("Type", {});
		}
		return Reference<Expression>();
	}
	bool unification(const Expression* lhs, const Expression* rhs) {
		if (lhs == nullptr || rhs == nullptr) {
			return false;
		}
		const int type_id = lhs->get_type_id();
		const int rhs_type_id = rhs->get_type_id();
		if (type_id != rhs_type_id) {
			return false;
		}
		if (type_id == IntLiteral::TYPE_ID) {
			const std::int32_t lhs_value = static_cast<const IntLiteral*>(lhs)->get_value();
			const std::int32_t rhs_value = static_cast<const IntLiteral*>(rhs)->get_value();
			return lhs_value == rhs_value;
		}
		else if (type_id == StringLiteral::TYPE_ID) {
			const StringView lhs_string = static_cast<const StringLiteral*>(lhs)->get_string();
			const StringView rhs_string = static_cast<const StringLiteral*>(rhs)->get_string();
			return lhs_string == rhs_string;
		}
		else if (type_id == Call::TYPE_ID) {
			const Call* lhs_call = static_cast<const Call*>(lhs);
			const Call* rhs_call = static_cast<const Call*>(rhs);
			const Entity* lhs_entity = get_entity(lhs_call->get_expression());
			const Entity* rhs_entity = get_entity(rhs_call->get_expression());
			if (lhs_entity == nullptr || rhs_entity == nullptr || lhs_entity != rhs_entity) {
				return false;
			}
			if (lhs_call->get_arguments().size() != rhs_call->get_arguments().size()) {
				return false;
			}
			for (std::size_t i = 0; i < lhs_call->get_arguments().size(); ++i) {
				if (!unification(lhs_call->get_arguments()[i], rhs_call->get_arguments()[i])) {
					return false;
				}
			}
			return true;
		}
		return false;
	}
	bool unification(const SignatureEntity* signature_entity, const std::vector<Reference<Expression>>& argument_types) {
		if (signature_entity->is_variadic()) {
			if (argument_types.size() < signature_entity->get_arguments().size() - 1) {
				return false;
			}
		}
		else {
			if (argument_types.size() != signature_entity->get_arguments().size()) {
				return false;
			}
		}
		for (std::size_t i = 0, j = 0; i < signature_entity->get_arguments().size(); ++i, ++j) {
			const Argument& argument = signature_entity->get_arguments()[i];
			if (argument.is_variadic()) {
				j = argument_types.size() - (signature_entity->get_arguments().size() - i);
			}
			else {
				if (argument.get_type() == nullptr) {
					continue;
				}
				// TODO: cache the result of this evaluation
				Reference<Expression> argument_type = evaluate(argument.get_type());
				if (!unification(argument_type, argument_types[j])) {
					return false;
				}
			}
		}
		return true;
	}
	Entity* find_entity(const StringView& name, const std::vector<Reference<Expression>>& argument_types, const Expression* expression = nullptr) {
		Entity* match_entity = nullptr;
		unsigned int match_count = 0;
		VariableMap* previous_variables = variables;
		VariableMap new_variables;
		variables = &new_variables;
		for (Entity* entity: program->get_entities()) {
			if (SignatureEntity* signature_entity = get_signature_entity(entity)) {
				if (signature_entity->get_name() == name && unification(signature_entity, argument_types)) {
					match_entity = signature_entity;
					++match_count;
				}
			}
		}
		variables = previous_variables;
		if (match_count != 1) {
			if (match_count == 0) {
				add_error(expression, "no matching function \"%\" found", name);
			}
			else {
				add_error(expression, "% matching functions \"%\" found", printer::number(match_count), name);
			}
			return nullptr;
		}
		return match_entity;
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
		else {
			add_error("invalid builtin function \"%\"", name);
		}
		return Reference<Expression>();
	}
	Reference<Expression> evaluate_function(Function* function, std::vector<Reference<Expression>>&& arguments) {
		VariableMap new_variables;
		for (std::size_t i = 0, j = 0; i < function->get_arguments().size(); ++i, ++j) {
			const Argument& argument = function->get_arguments()[i];
			if (argument.is_variadic()) {
				const std::size_t new_j = arguments.size() - (function->get_arguments().size() - i);
				std::vector<Reference<Expression>> elements;
				for (std::size_t k = j; k <= new_j; ++k) {
					elements.push_back(std::move(arguments[k]));
				}
				new_variables.set(argument.get_name(), new TupleLiteral(std::move(elements)));
				j = new_j;
			}
			else {
				new_variables.set(argument.get_name(), std::move(arguments[j]));
			}
		}
		Entity* previous_current_entity = current_entity;
		current_entity = function;
		evaluate(function->get_block(), &new_variables);
		current_entity = previous_current_entity;
		return std::move(return_value);
	}
	Reference<Expression> evaluate_call(const StringView& name, std::vector<Reference<Expression>>&& arguments, const Expression* expression = nullptr) {
		std::vector<Reference<Expression>> argument_types;
		for (const Expression* argument: arguments) {
			Reference<Expression> argument_type = get_type(argument);
			if (argument_type == nullptr) {
				return Reference<Expression>();
			}
			argument_types.push_back(std::move(argument_type));
		}
		Entity* entity = find_entity(name, argument_types, expression);
		if (Function* function = as<Function>(entity)) {
			return evaluate_function(function, std::move(arguments));
		}
		else if (BuiltinFunction* function = as<BuiltinFunction>(entity)) {
			return evaluate_builtin_function(function, std::move(arguments));
		}
		else if (entity) {
			return new Call(new EntityReference(entity), std::move(arguments));
		}
		return Reference<Expression>();
	}
	void evaluate(const std::vector<Reference<Expression>>& expressions, std::vector<Reference<Expression>>& new_expressions) {
		for (const Expression* expression: expressions) {
			if (const Spread* spread = as<Spread>(expression)) {
				Reference<Expression> tuple = evaluate(spread->get_expression());
				TupleLiteral* tuple_literal = as<TupleLiteral>(tuple);
				if (tuple_literal == nullptr) {
					add_error(spread, "spread expression is not a tuple literal");
					continue;
				}
				for (Reference<Expression>& element: tuple_literal->get_elements()) {
					new_expressions.push_back(std::move(element));
				}
			}
			else {
				new_expressions.push_back(evaluate(expression));
			}
		}
	}
	Reference<Expression> evaluate(const Expression* expression) {
		if (expression == nullptr) {
			return Reference<Expression>();
		}
		if (auto* e = as<IntLiteral>(expression)) {
			return new IntLiteral(e->get_value());
		}
		else if (auto* e = as<StringLiteral>(expression)) {
			return new StringLiteral(e->get_string().to_string());
		}
		else if (auto* e = as<CharLiteral>(expression)) {
			StringView string_view = e->get_string();
			const std::int32_t value = next_code_point(string_view);
			if (!string_view.empty()) {
				add_error(expression, "char literal contains more than one code point");
				return Reference<Expression>();
			}
			return new IntLiteral(value);
		}
		else if (auto* e = as<TupleLiteral>(expression)) {
			std::vector<Reference<Expression>> elements;
			evaluate(e->get_elements(), elements);
			return new TupleLiteral(std::move(elements));
		}
		else if (auto* e = as<StructLiteral>(expression)) {
			Reference<Expression> type = evaluate(e->get_type());
			std::vector<StructLiteral::Member> members;
			for (const StructLiteral::Member& member: e->get_members()) {
				members.emplace_back(member.get_name().to_string(), evaluate(member.get_expression()));
			}
			return new StructLiteral(std::move(type), std::move(members));
		}
		else if (auto* e = as<Name>(expression)) {
			const StringView name = e->get_name();
			const Expression* expression = variables->look_up(name);
			if (expression) {
				return copy_value(expression);
			}
			else {
				return new FunctionLiteral(name.to_string());
			}
		}
		else if (auto* e = as<Assignment>(expression)) {
			const StringView name = get_name(e->get_left());
			Reference<Expression> expression = evaluate(e->get_right());
			if (!variables->update(name, copy_value(expression))) {
				add_error(e->get_left(), "undefined variable \"%\"", name);
			}
			return expression;
		}
		else if (auto* e = as<Spread>(expression)) {
			add_error(expression, "invalid spread");
			return Reference<Expression>();
		}
		else if (auto* e = as<Call>(expression)) {
			Reference<Expression> function = evaluate(e->get_expression());
			if (auto* enum_constructor = as<EnumConstructor>(function)) {
				if (e->get_arguments().size() != 1) {
					add_error(expression, "invalid number of arguments, expected 1 argument");
					return Reference<Expression>();
				}
				Reference<Expression> value = evaluate(e->get_arguments()[0]);
				return new EnumLiteral(std::move(enum_constructor->get_type()), std::move(enum_constructor->get_tag()), std::move(value));
			}
			StringView name;
			std::vector<Reference<Expression>> arguments;
			if (auto* function_literal = as<FunctionLiteral>(function)) {
				name = function_literal->get_name();
				for (Reference<Expression>& argument: function_literal->get_arguments()) {
					arguments.push_back(std::move(argument));
				}
			}
			else {
				name = "call";
				arguments.push_back(std::move(function));
			}
			evaluate(e->get_arguments(), arguments);
			return evaluate_call(name, std::move(arguments), expression);
		}
		else if (auto* e = as<Accessor>(expression)) {
			Reference<Expression> left = evaluate(e->get_left());
			if (auto* string_literal = as<StringLiteral>(left)) {
				Reference<Expression> right = evaluate(e->get_right());
				const std::int32_t* index = get_constant_int(right);
				if (index && *index >= 0 && *index < string_literal->get_string().size()) {
					return new IntLiteral(string_literal->get_string()[*index]);
				}
			}
			else if (auto* tuple_literal = as<TupleLiteral>(left)) {
				Reference<Expression> right = evaluate(e->get_right());
				const std::int32_t* index = get_constant_int(right);
				if (index && *index >= 0 && *index < tuple_literal->get_elements().size()) {
					return std::move(tuple_literal->get_elements()[*index]);
				}
			}
			else if (auto* struct_literal = as<StructLiteral>(left)) {
				const StringView name = get_constant_string(e->get_right());
				for (StructLiteral::Member& member: struct_literal->get_members()) {
					if (member.get_name() == name) {
						return std::move(member.get_expression());
					}
				}
			}
			else if (auto* call = as<Call>(left)) {
				if (as<Enumeration>(get_entity(call->get_expression()))) {
					const StringView name = get_constant_string(e->get_right());
					return new EnumConstructor(std::move(left), name.to_string());
				}
			}
			if (const StringView name = get_constant_string(e->get_right())) {
				return new FunctionLiteral(name.to_string(), std::move(left));
			}
			return Reference<Expression>();
		}
		return Reference<Expression>();
	}
	Result evaluate_(const Block* block) {
		for (const Statement* statement: block->get_statements()) {
			if (auto* s = as<BlockStatement>(statement)) {
				const Result result = evaluate(s->get_block());
				if (result != Result::OK) {
					return result;
				}
			}
			else if (auto* s = as<LetStatement>(statement)) {
				StringView name = get_name(s->get_variable());
				variables->set(name, evaluate(s->get_expression()));
			}
			else if (auto* s = as<IfStatement>(statement)) {
				Reference<Expression> condition = evaluate(s->get_condition());
				const Block* block;
				if (is_truthy(condition)) {
					block = s->get_then_block();
				}
				else {
					block = s->get_else_block();
				}
				const Result result = evaluate(block);
				if (result != Result::OK) {
					return result;
				}
			}
			else if (auto* s = as<SwitchStatement>(statement)) {
				Reference<Expression> switch_expression = evaluate(s->get_expression());
				EnumLiteral* enum_literal = as<EnumLiteral>(switch_expression);
				if (enum_literal == nullptr) {
					add_error(s->get_expression(), "switch expression is not an enum");
					continue;
				}
				VariableMap new_variables(variables);
				if (auto* name = as<Name>(s->get_expression())) {
					new_variables.set(name->get_name(), std::move(enum_literal->get_value()));
				}
				for (const SwitchStatement::Case& c: s->get_cases()) {
					if (c.get_name() == enum_literal->get_tag()) {
						const Result result = evaluate(c.get_block(), &new_variables);
						if (result != Result::OK) {
							return result;
						}
					}
				}
			}
			else if (auto* s = as<WhileStatement>(statement)) {
				while (true) {
					Reference<Expression> condition = evaluate(s->get_condition());
					if (!is_truthy(condition)) {
						break;
					}
					const Result result = evaluate(s->get_block());
					if (result == Result::BREAK) {
						break;
					}
					if (result == Result::CONTINUE) {
						continue;
					}
					if (result != Result::OK) {
						return result;
					}
				}
			}
			else if (auto* s = as<ReturnStatement>(statement)) {
				return_value = evaluate(s->get_expression());
				return Result::RETURN;
			}
			else if (auto* s = as<BreakStatement>(statement)) {
				return Result::BREAK;
			}
			else if (auto* s = as<ContinueStatement>(statement)) {
				return Result::CONTINUE;
			}
			else if (auto* s = as<ExpressionStatement>(statement)) {
				evaluate(s->get_expression());
			}
		}
		return Result::OK;
	}
	Result evaluate(const Block* block, VariableMap* new_variables) {
		VariableMap* previous_variables = variables;
		variables = new_variables;
		const Result result = evaluate_(block);
		variables = previous_variables;
		return result;
	}
	Result evaluate(const Block* block) {
		VariableMap new_variables(variables);
		return evaluate(block, &new_variables);
	}
public:
	Pass1(Program* program, Diagnostics& diagnostics): program(program), diagnostics(diagnostics) {}
	void run() {
		Function* main_function = as<Function>(find_entity("main", {}));
		if (main_function == nullptr) {
			return;
		}
		evaluate_function(main_function, {});
	}
};

void pass1(Program* program, Diagnostics& diagnostics) {
	Pass1(program, diagnostics).run();
}
