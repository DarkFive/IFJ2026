```
1   <program>                -> KW_IMPORT T_IDENT T_DOT T_MUL T_EOL <function_list> T_EOF
2   <function_list>          -> <function_def> <function_list>
3   <function_list>          -> ε
4   <function_def>           -> <main_annotation> KW_DEF T_IDENT T_LPAREN <params> T_RPAREN <type_annotation> T_ASSIGN <function_body>
5   <main_annotation>        -> T_AT_MAIN <opt_newline>
6   <main_annotation>        -> ε
7   <params>                 -> <param> <more_params>
8   <params>                 -> ε
9   <type_annotation>        -> T_COLON <type>
10  <type_annotation>        -> ε
11  <function_body>          -> <expression> T_EOL
12  <function_body>          -> <block>
13  <opt_newline>            -> T_EOL
14  <opt_newline>            -> ε
15  <param>                  -> T_IDENT T_COLON <type>
16  <more_params>            -> T_COMMA <param> <more_params>
17  <more_params>            -> ε
18  <type>                   -> KW_INT
19  <type>                   -> KW_DOUBLE
20  <type>                   -> KW_STRING
21  <type>                   -> KW_UNIT
22  <block>                  -> T_EOL T_INDENT <statement_list> T_DEDENT
23  <statement_list>         -> <statement> <more_statements>
24  <statement>              -> <var_kind> T_IDENT <type_annotation> T_ASSIGN <expression> <statement_end>
25  <statement>              -> T_IDENT <after_identifier>
26  <statement>              -> KW_RETURN <return_value> <statement_end>
27  <statement>              -> KW_WHILE <expression> KW_DO <block>
28  <statement>              -> KW_IF <expression> KW_THEN <block> <else_part>
29  <statement>              -> <expression_without_id> <statement_end>
30  <more_statements>        -> <statement> <more_statements>
31  <more_statements>        -> ε
32  <var_kind>               -> KW_VAL
33  <var_kind>               -> KW_VAR
34  <statement_end>          -> T_SEMICOLON
35  <statement_end>          -> T_EOL
36  <after_identifier>       -> T_ASSIGN <expression> <statement_end>
37  <after_identifier>       -> <expression_rest> <statement_end>
38  <return_value>           -> <expression>
39  <return_value>           -> ε
40  <type>                   -> KW_BOOLEAN
41  <else_part>              -> KW_ELSE <else_body>
42  <else_part>              -> ε
43  <else_body>              -> <block>
44  <else_body>              -> KW_IF <expression> KW_THEN <block> <else_part>
```
