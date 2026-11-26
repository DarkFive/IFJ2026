#!/usr/bin/env bash
# Autor: Jan Cejka (xcejkaj00)
#        Ivan Smatana (xsmatai00)
set -u

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"

COMPILER="$ROOT_DIR/ifj26"
INTERPRETER="$ROOT_DIR/tests/ic26int"
TMP_DIR="/tmp/ifj26_e2e_suite"
mkdir -p "$TMP_DIR"

if [ ! -x "$COMPILER" ]; then
    echo "Prekladac '$COMPILER' nenalezen, spoustim make..."
    make -C "$ROOT_DIR" || exit 1
fi

if [ ! -x "$INTERPRETER" ]; then
    echo "CHYBA: Interpret '$INTERPRETER' neexistuje nebo nema prava ke spusteni."
    exit 1
fi

PASS=0
FAIL=0

run_valid() {
    local name="$1"
    local src="$2"
    local stdin_data="$3"
    local expected_out="$4"

    local src_file="$TMP_DIR/${name}.ifj26"
    local code_file="$TMP_DIR/${name}.code"
    local in_file="$TMP_DIR/${name}.in"
    local out_file="$TMP_DIR/${name}.out"

    printf "%b" "$src" > "$src_file"
    printf "%b" "$stdin_data" > "$in_file"

    "$COMPILER" < "$src_file" > "$code_file" 2>"$TMP_DIR/${name}.comp.err"
    local comp_rc=$?
    if [ $comp_rc -ne 0 ]; then
        echo "[FAIL] $name -> Prekladac vratil kod $comp_rc (ocekavano 0)"
        cat "$TMP_DIR/${name}.comp.err"
        FAIL=$((FAIL + 1))
        return
    fi

    "$INTERPRETER" "$code_file" < "$in_file" > "$out_file" 2>"$TMP_DIR/${name}.int.err"
    local int_rc=$?
    if [ $int_rc -ne 0 ]; then
        echo "[FAIL] $name -> Interpret vratil kod $int_rc (ocekavano 0)"
        cat "$TMP_DIR/${name}.int.err"
        FAIL=$((FAIL + 1))
        return
    fi

    local actual_out
    actual_out=$(cat "$out_file")
    if [ "$actual_out" = "$expected_out" ]; then
        echo "[PASS] $name"
        PASS=$((PASS + 1))
    else
        echo "[FAIL] $name -> Nesouhlasi vystup!"
        echo "  Ocekavano:  '$expected_out'"
        echo "  Skutecnost: '$actual_out'"
        FAIL=$((FAIL + 1))
    fi
}

run_compile_err() {
    local name="$1"
    local src="$2"
    local expected_rc="$3"

    local src_file="$TMP_DIR/${name}.ifj26"
    local code_file="$TMP_DIR/${name}.code"
    printf "%b" "$src" > "$src_file"

    "$COMPILER" < "$src_file" > "$code_file" 2>/dev/null
    local actual_rc=$?
    if [ $actual_rc -eq "$expected_rc" ]; then
        echo "[PASS] $name (exit $actual_rc)"
        PASS=$((PASS + 1))
    else
        echo "[FAIL] $name -> Ocekavan exit kod $expected_rc, ziskan $actual_rc"
        FAIL=$((FAIL + 1))
    fi
}

run_runtime_err() {
    local name="$1"
    local src="$2"
    local expected_rc="$3"

    local src_file="$TMP_DIR/${name}.ifj26"
    local code_file="$TMP_DIR/${name}.code"
    printf "%b" "$src" > "$src_file"

    "$COMPILER" < "$src_file" > "$code_file" 2>/dev/null
    local comp_rc=$?
    if [ $comp_rc -ne 0 ]; then
        echo "[FAIL] $name -> Prekladac neocekavane selhal s kodem $comp_rc"
        FAIL=$((FAIL + 1))
        return
    fi

    "$INTERPRETER" "$code_file" >/dev/null 2>/dev/null
    local int_rc=$?
    if [ $int_rc -eq "$expected_rc" ]; then
        echo "[PASS] $name (runtime exit $int_rc)"
        PASS=$((PASS + 1))
    else
        echo "[FAIL] $name -> Ocekavan runtime exit $expected_rc, ziskan $int_rc"
        FAIL=$((FAIL + 1))
    fi
}

echo "=== 1. PLATNE PROGRAMY V IFJ26 ==="

# 1. Faktoriál bez explicitního return + readInt()
run_valid "01_factorial_implicit_ret" \
'import ifj26.*

def factorial(n: Int): Int =
    var result = 1
    var i: Int = n
    while i > 1 do
        result = result * i
        i = i - 1
    result

@main def runFoo(): Unit =
    val n = readInt()
    val res = factorial(n)
    print(res)
' \
"6\n" \
"720"

# 2. Rekurze, volání před definicí funkce a jednořádkové funkce
run_valid "02_recursion_and_oneliners" \
'import ifj26.*

@main def main(): Unit =
    val a = fib(8)
    val b = add(a, 9)
    print(b)

def add(x: Int, y: Int): Int = x + y

def fib(n: Int): Int =
    if n <= 1 then
        return n
    else
        val r1 = fib(n - 1)
        val r2 = fib(n - 2)
        return r1 + r2
' \
"" \
"30"

# 3. Implicitní konverze Int -> Double (proměnná, přiřazení, parametr, návrat)
run_valid "03_int_to_double_conversions" \
'import ifj26.*

def takeDouble(x: Double): Double = x + 0.5

def retDouble(): Double =
    return 10

@main def main(): Unit =
    var a: Double = 5
    a = 7
    val b = takeDouble(3)
    val c = retDouble()
    print(toInt(a + b + c))
' \
"" \
"20"

def_helper_test3='import ifj26.*

def takeDouble(x: Double): Double = x + 0.5

def retDouble(): Double =
    return 10

@main def main(): Unit =
    var a: Double = 5
    a = 7
    val b = takeDouble(3)
    val c = retDouble()
    print(toInt(a + b + c))
'

# 4. Shadowing proměnných v blocích a vestavěné funkce (subStr, ord, chr, toStr)
run_valid "04_scope_and_builtins" \
'import ifj26.*

@main def main(): Unit =
    var x = 10
    if x == 10 then
        var x = 42
        print(x)
        print("|")
    else
        ()
    print(x)
    print("|")
    val s = "IFJ" + "2026"
    print(subStr(s, 3, 7))
    print("|")
    print("[")
    print(subStr(s, 3, 3))
    print("]|")
    print(strLength(s))
    print("|")
    print(ord(chr(65), 0))
    print("|")
    print(toStr(()))
' \
"" \
"42|10|2026|[]|7|65|()"

# 5. Vstupy readLine, readInt (neplatný vstup -> 0), readDouble (neplatný vstup -> 0.0)
run_valid "05_io_functions" \
'import ifj26.*

@main def main(): Unit =
    val line = readLine()
    val okInt = readInt()
    val badInt = readInt()
    val okDbl = readDouble()
    val badDbl = readDouble()
    print(line)
    print("|")
    print(okInt)
    print("|")
    print(badInt)
    print("|")
    print(toInt(okDbl + 0.5))
    print("|")
    print(toInt(badDbl))
' \
"Ahoj\n123\nnecislo\n4.75\nspatne\n" \
$'Ahoj\n|123|0|5|0'

echo ""
echo "=== 2. CHYBOVE STAVY PREKLADACE (EXIT 1..7) ==="

# 1: Lexikální chyba (tabulátor v odsazení)
run_compile_err "err01_lex_tab" \
'import ifj26.*
@main def main(): Unit =
	print(1)
' 1

# 2: Syntaktická chyba (chybějící prolog import ifj26.*)
run_compile_err "err02_syntax_prolog" \
'@main def main(): Unit =
    print(1)
' 2

# 3: Sémantická chyba - nedefinovaná funkce / chybějící @main
run_compile_err "err03_undef_main" \
'import ifj26.*
def foo(): Unit =
    print(1)
' 3

# 4: Sémantická chyba - redefinice proměnné ve stejném bloku
run_compile_err "err04_redef_var" \
'import ifj26.*
@main def main(): Unit =
    val x = 1
    val x = 2
' 4

# 5: Sémantická chyba - špatný počet/typ argumentů
run_compile_err "err05_bad_args" \
'import ifj26.*
def f(a: Int): Int = a
@main def main(): Unit =
    val x = f(1, 2)
' 5

# 6: Sémantická chyba - typová nekompatibilita
run_compile_err "err06_type_error" \
'import ifj26.*
@main def main(): Unit =
    val x = 5 + "ahoj"
' 6

# 7: Sémantická chyba - přiřazení do nemodifikovatelné proměnné val
run_compile_err "err07_immutable_val" \
'import ifj26.*
@main def main(): Unit =
    val x = 10
    x = 20
' 7

echo ""
echo "=== 3. BEHOVE CHYBY INTERPRETU (EXIT 40, 57) ==="

# 40: subStr mimo meze
run_runtime_err "rt40_substr_bounds" \
'import ifj26.*
@main def main(): Unit =
    val s = subStr("abc", 1, 5)
' 40

# 57: Dělení nulou
run_runtime_err "rt57_div_zero" \
'import ifj26.*
@main def main(): Unit =
    val x = 10 / 0
' 57

echo ""
echo "=== 3B. POKROCILE A HRANICNI E2E TESTY ==="

# 6. Vnořené volání funkcí v argumentech + vzájemná rekurze
run_valid "06_nested_calls_mutual_rec" \
'import ifj26.*

def isEven(n: Int): Int =
    if n == 0 then
        return 1
    else
        return isOdd(n - 1)

def isOdd(n: Int): Int =
    if n == 0 then
        return 0
    else
        return isEven(n - 1)

def sum3(a: Int, b: Int, c: Int): Int = a + b + c

@main def main(): Unit =
    val nested = sum3(isEven(6), isOdd(5), strLength(subStr("IFJ2026_compiler", 3, 10)))
    print(nested)
' \
"" \
"9"

# 7. Tříúrovňový shadowing proměnných a předčasný return z vnořených bloků
run_valid "07_deep_shadowing_early_return" \
'import ifj26.*

def findFirstGreater(limit: Int): Int =
    var i = 0
    while i < 10 do
        if i * i > limit then
            return i
        else
            i = i + 1
    return -1

@main def main(): Unit =
    var x = 1
    if x == 1 then
        var x = 2
        var j = 0
        while j < 2 do
            var x = 3
            print(x)
            j = j + 1
        print("|")
        print(x)
    else
        ()
    print("|")
    print(x)
    print("|")
    print(findFirstGreater(20))
' \
"" \
"33|2|1|5"

# 8. Relační operátory nad Int, Double, String a Unit
run_valid "08_relational_operators" \
'import ifj26.*

@main def main(): Unit =
    if 5 == 5.0 then
        print("1")
    else
        print("0")
    if 3 < 3.5 then
        print("1")
    else
        print("0")
    if 4.0 >= 4 then
        print("1")
    else
        print("0")
    if "abc" < "abd" then
        print("1")
    else
        print("0")
    if "a" != "b" then
        print("1")
    else
        print("0")
    if () == () then
        print("1")
    else
        print("0")
' \
"" \
"111111"

# 9. Číselné literály s podtržítky, exponenty, víceřádkové řetězce a escape sekvence
run_valid "09_literals_and_escapes" \
'import ifj26.*

@main def main(): Unit =
    val big = 1_000 + 2_50
    val sci = 1.5e2
    val esc = "A\\tB#\\\\C"
    val multi = """line1
line2"""
    print(big)
    print("|")
    print(toInt(sci))
    print("|")
    print(esc)
    print("|")
    print(strLength(multi))
' \
"" \
$'1250|150|A\tB#\\C|11'

# 10. Odvození návratového typu funkce (bez explicitní anotace v hlavičce)
run_valid "10_return_type_inference" \
'import ifj26.*

def inferredDouble(a: Int) = a + 2.5

def inferredUnit(msg: String) =
    print(msg)

@main def main() =
    val d = inferredDouble(4)
    inferredUnit(toStr(toInt(d)))
' \
"" \
"6"

# 11. Sémantická chyba 6: Rekurzivní funkce bez uvedeného návratového typu
run_compile_err "err08_rec_without_type" \
'import ifj26.*

def badRec(n: Int) =
    if n <= 0 then
        return 0
    else
        return badRec(n - 1)

@main def main(): Unit =
    val x = badRec(3)
' 6

# 12. BOOLTHEN: Uložení relačního výrazu (Boolean) do proměnné je povolené
run_valid "09_bool_in_var" \
'import ifj26.*

@main def main(): Unit =
    val flag = 5 > 3
    print(flag)
' \
"" \
"true"

# 13. Sémantická chyba 6: Zakázaná implicitní konverze Double -> Int
run_compile_err "err10_double_to_int_implicit" \
'import ifj26.*

@main def main(): Unit =
    val x: Int = 3.14
' 6

# 14. Syntaktická chyba 2: Řetězení relačních operátorů (a < b < c)
run_compile_err "err11_chained_relations" \
'import ifj26.*

@main def main(): Unit =
    if 1 < 2 < 3 then
        print(1)
    else
        print(0)
' 2

# 15. Běhová chyba 40: Záporný počáteční index v subStr
run_runtime_err "rt40_substr_neg_start" \
'import ifj26.*

@main def main(): Unit =
    val s = subStr("abc", -1, 2)
' 40

# 16. Běhová chyba 58 (chyba instrukce INT2CHAR): chr mimo rozsah ASCII
run_runtime_err "rt58_chr_out_of_range" \
'import ifj26.*

@main def main(): Unit =
    val c = chr(256)
' 58

echo ""
echo "=== 3C. KOMPLEXNI ALGORITMICKE A ZALUDNE TESTY ==="

# 17. Výpočet mocniny a kombinatorického čísla (C(n, k)) přes rekurzivní faktoriál + sdílení jmen proměnných a funkcí
run_valid "11_combinatorics_and_name_collision" \
'import ifj26.*

def fact(n: Int): Int =
    if n <= 1 then
        return 1
    else
        return n * fact(n - 1)

def comb(n: Int, k: Int): Int =
    val num = fact(n)
    val den = fact(k) * fact(n - k)
    return num / den

@main def main(): Unit =
    // Proměnná pojmenovaná stejně jako funkce (oddělené jmenné prostory)
    val fact = comb(6, 2)
    val comb = fact + comb(5, 3)
    print(fact)
    print("|")
    print(comb)
' \
"" \
"15|25"

# 18. Numerický výpočet odmocniny (Babylonská metoda nad Double) + implicitní konverze Int -> Double
run_valid "12_babylonian_sqrt_double" \
'import ifj26.*

def absDiff(a: Double, b: Double): Double =
    if a >= b then
        return a - b
    else
        return b - a

def sqrtApprox(x: Double): Double =
    var guess: Double = x
    var eps = 0.0001
    while absDiff(guess * guess, x) > eps do
        guess = (guess + x / guess) / 2
    return guess

@main def main(): Unit =
    val s1 = sqrtApprox(25)
    val s2 = sqrtApprox(2.0)
    // 5.0 * 100 = 500; 1.4142... * 100 = 141
    print(toInt(s1 * 100 + 0.5))
    print("|")
    print(toInt(s2 * 100))
' \
"" \
"500|141"

# 19. Práce s textem: obrácení řetězce (reverseString) + detekce palindromu přes subStr a ord
run_valid "13_string_palindrome_and_reverse" \
'import ifj26.*

def reverseStr(s: String): String =
    var res = ""
    var i = strLength(s)
    while i > 0 do
        val ch = subStr(s, i - 1, i)
        res = res + ch
        i = i - 1
    return res

def isPalindrome(s: String): Int =
    val rev = reverseStr(s)
    if s == rev then
        return 1
    else
        return 0

@main def main(): Unit =
    val w1 = "radar"
    val w2 = "ifj2026"
    print(reverseStr(w2))
    print("|")
    print(isPalindrome(w1))
    print("|")
    print(isPalindrome(w2))
' \
"" \
"6202jfi|1|0"
# 20. Vnořené blokové komentáře /* /* ... */ */ a víceřádkové výrazy uvnitř závorek
run_valid "14_nested_comments_multiline_expr" \
'import ifj26.*

/* Vnejsi komentar
   /* Vnoreny komentar uvnitr vnejsiho */
   pokracovani vnejsiho komentare
*/
def calc(
    a: Int,
    b: Int,
    c: Int
    ): Int =
    val res = (
        a * 2 +
        (
            b * 3 -
            c
        )
        )
    return res

@main def main(): Unit =
    print(calc(
        10,
        20,
        5
        ))
' \
"" \
"75"
# 21. Vnořený if-else bez explicitního return u funkcí s odvozeným typem Unit
run_valid "15_nested_if_unit_inference" \
'import ifj26.*

def classify(n: Int) =
    if n < 0 then
        print("NEG")
    else
        if n == 0 then
            print("ZERO")
        else
            print("POS")

@main def main(): Unit =
    classify(-5)
    print("|")
    classify(0)
    print("|")
    classify(7)
' \
"" \
"NEG|ZERO|POS"

# 22. Vyhodnocení výrazu u return ve funkci typu Unit (vedlejší efekt volání funkce se musí provést!)
run_valid "16_unit_return_side_effect" \
'import ifj26.*

def sideEffect(): Int =
    print("OK")
    return 42

def testUnitReturn(): Unit =
    return sideEffect()

@main def main(): Unit =
    testUnitReturn()
' \
"" \
"OK"

# 23. Lexikální chyba 1: Nulou začínající celočíselný literál (např. 0123)
run_compile_err "err12_leading_zero_int" \
'import ifj26.*
@main def main(): Unit =
    val x = 0123
' 1

# 24. Lexikální chyba 1: Špatné odsazení při návratu z vnořeného bloku (dedent na neexistující úroveň)
run_compile_err "err13_bad_dedent" \
'import ifj26.*
@main def main(): Unit =
    if 1 == 1 then
        print(1)
      else
        print(2)
' 1

# 25. Sémantická chyba 6: Volání funkce před její definicí BEZ uvedeného návratového typu, pokud je rekurzivní
run_compile_err "err14_mutual_rec_no_type" \
'import ifj26.*

def f(n: Int) =
    if n <= 0 then
        return 0
    else
        return g(n - 1)

def g(n: Int) =
    if n <= 0 then
        return 0
    else
        return f(n - 1)

@main def main(): Unit =
    print(f(3))
' 6

# 26. Sémantická chyba 7: Pokus o přiřazení do parametru funkce (parametry jsou nemodifikovatelné val)
run_compile_err "err15_assign_to_param" \
'import ifj26.*

def modifyParam(p: Int): Int =
    p = p + 1
    return p

@main def main(): Unit =
    print(modifyParam(5))
' 7

# 27. Sémantická chyba 5: Špatný typ argumentu u vestavěné funkce (ord očekává String a Int)
run_compile_err "err16_builtin_wrong_arg_type" \
'import ifj26.*
@main def main(): Unit =
    val x = ord(123, 0)
' 5

echo ""
echo "=== 3D. POKROCILE VYSTUPNI TESTY (VSTUP -> OCEKAVANY VYSTUP) ==="

# 17. Ackermannova funkce (hluboká dvoufázová rekurze s 2 parametry)
run_valid "17_ackermann" \
'import ifj26.*

def ack(m: Int, n: Int): Int =
    if m == 0 then
        return n + 1
    else
        if n == 0 then
            return ack(m - 1, 1)
        else
            return ack(m - 1, ack(m, n - 1))

@main def main(): Unit =
    print(ack(0, 0))
    print("|")
    print(ack(1, 2))
    print("|")
    print(ack(2, 2))
    print("|")
    print(ack(3, 2))
' \
"" \
"1|4|7|29"

# 18. Euklidův algoritmus (NSD) + simulace operátoru modulo přes celočíselné dělení
run_valid "18_gcd_modulo" \
'import ifj26.*

def mod(a: Int, b: Int): Int =
    val q = a / b
    return a - q * b

def gcd(a: Int, b: Int): Int =
    var x = a
    var y = b
    while y != 0 do
        val r = mod(x, y)
        x = y
        y = r
    return x

@main def main(): Unit =
    print(gcd(48, 18))
    print("|")
    print(gcd(101, 103))
    print("|")
    print(gcd(0, 25))
' \
"" \
"6|1|25"

# 19. Převod textu na velká písmena (toUpperCase přes subStr, ord a chr) + okrajové vstupy ord()
run_valid "19_ascii_to_upper" \
'import ifj26.*

def toUpper(s: String): String =
    var res = ""
    var i = 0
    val len = strLength(s)
    while i < len do
        val code = ord(s, i)
        if code >= 97 then
            if code <= 122 then
                res = res + chr(code - 32)
            else
                res = res + subStr(s, i, i + 1)
        else
            res = res + subStr(s, i, i + 1)
        i = i + 1
    return res

@main def main(): Unit =
    print(toUpper("Ifj2026_vut!"))
    print("|")
    print(ord("", 0))
    print("|")
    print(ord("abc", -5))
    print("|")
    print(ord("abc", 3))
' \
"" \
"IFJ2026_VUT!|-1|-1|-1"

# 20. Záludné aritmetické výrazy, priorita, unární minus a dělení záporných čísel
run_valid "20_tricky_expressions" \
'import ifj26.*

@main def main(): Unit =
    val a = -5 * -2 + -3
    val b = 100 / 5 / 2
    val c = -7 / 2
    val d = 10 - (3 - (2 - 1))
    val e = ((2 + 3) * 2.5) - 1
    print(a)
    print("|")
    print(b)
    print("|")
    print(c)
    print("|")
    print(d)
    print("|")
    print(toInt(e * 10))
' \
"" \
"7|10|-3|8|115"

# 21. Prázdný víceřádkový řetězec, prázdný klasický řetězec a escapování uvozovek
run_valid "21_empty_and_escaped_strings" \
'import ifj26.*

@main def main(): Unit =
    val e1 = ""
    val e2 = """"""
    val q = "\"IFJ\""
    print("[")
    print(e1)
    print(e2)
    print("]|")
    print(strLength(e1) + strLength(e2))
    print("|")
    print(q)
    print("|")
    print(strLength(q))
' \
"" \
"[]|0|\"IFJ\"|5"

# 22. Včasný return uvnitř @main (zbytek kódu za return se nesmí provést)
run_valid "22_early_return_in_main" \
'import ifj26.*

@main def main(): Unit =
    var x = 1
    while x < 10 do
        if x == 4 then
            print(x)
            return
        else
            x = x + 1
    print(999)
' \
"" \
"4"

# 23. Výpočet faktoriálu a mocniny pomocí jednořádkových rekurzivních funkcí s ternárním rozvětvením přes if
run_valid "23_power_and_series" \
'import ifj26.*

def powInt(base: Int, exp: Int): Int =
    if exp == 0 then
        return 1
    else
        return base * powInt(base, exp - 1)

def geomSum(r: Int, n: Int): Int =
    var sum = 0
    var i = 0
    while i <= n do
        sum = sum + powInt(r, i)
        i = i + 1
    return sum

@main def main(): Unit =
    // 2^0 + 2^1 + 2^2 + 2^3 + 2^4 = 1 + 2 + 4 + 8 + 16 = 31
    print(geomSum(2, 4))
    print("|")
    print(powInt(3, 4))
' \
"" \
"31|81"

echo ""
echo "=== 3E. DALSI VYSTUPNI TESTY (ALGORITMY A OKRAJOVE PRIPADY) ==="

# 24. Collatzův problém (3n + 1) – kombinace while, if-else, celočíselného dělení a násobení
run_valid "24_collatz_steps" \
'import ifj26.*

def collatzSteps(start: Int): Int =
    var n = start
    var steps = 0
    while n != 1 do
        if (n / 2) * 2 == n then
            n = n / 2
        else
            n = 3 * n + 1
        steps = steps + 1
    return steps

@main def main(): Unit =
    print(collatzSteps(1))
    print("|")
    print(collatzSteps(6))
    print("|")
    print(collatzSteps(27))
' \
"" \
"0|8|111"

# 25. Hledání podřetězce (indexOf) přes subStr a předčasný return z cyklu
run_valid "25_string_index_of" \
'import ifj26.*

def indexOf(haystack: String, needle: String): Int =
    val hLen = strLength(haystack)
    val nLen = strLength(needle)
    if nLen == 0 then
        return 0
    else
        ()
    var i = 0
    while i + nLen <= hLen do
        if subStr(haystack, i, i + nLen) == needle then
            return i
        else
            i = i + 1
    return -1

@main def main(): Unit =
    print(indexOf("prekladac_ifj2026", "ifj"))
    print("|")
    print(indexOf("prekladac_ifj2026", "2026"))
    print("|")
    print(indexOf("prekladac_ifj2026", "xyz"))
    print("|")
    print(indexOf("abc", ""))
' \
"" \
"10|13|-1|0"

# 26. Aproximace PI (Leibnizova řada) – práce s Double v cyklu a střídání znamének
run_valid "26_leibniz_pi_approx" \
'import ifj26.*

def approxPi(terms: Int): Double =
    var sum = 0.0
    var sign = 1.0
    var i = 0
    while i < terms do
        val denom = 2 * i + 1
        sum = sum + sign / denom
        sign = -sign
        i = i + 1
    return sum * 4

@main def main(): Unit =
    // 1000 členů dá ~3.14059 -> * 1000 = 3140
    val pi = approxPi(1000)
    print(toInt(pi * 1000))
' \
"" \
"3140"

# 27. Komentáře a prázdné řádky před prologem + více příkazů oddělených středníkem (;)
run_valid "27_comments_before_prolog_and_semicolons" \
'
// Komentar pred prologem
/* Blokovy komentar pred prologem */

import ifj26.*

@main def main(): Unit =
    var a = 1; var b = 2; var c = a + b
    a = a + 10; b = b * 5; c = a + b
    print(c)
' \
"" \
"21"

# 28. Hraniční hodnoty ASCII v chr() (0 a 127) a zpětný převod přes ord()
run_valid "28_ascii_bounds_chr_ord" \
'import ifj26.*

@main def main(): Unit =
    val s0 = chr(0)
    val s127 = chr(127)
    print(strLength(s0))
    print("|")
    print(ord(s0, 0))
    print("|")
    print(ord(s127, 0))
' \
"" \
"1|0|127"

# 29. Vícenásobná rekurze: kombinační číslo pomocí Pascalova trojúhelníku C(n, k) = C(n-1, k-1) + C(n-1, k)
run_valid "29_pascal_triangle_recursion" \
'import ifj26.*

def pascal(n: Int, k: Int): Int =
    if k == 0 then
        return 1
    else
        if k == n then
            return 1
        else
            return pascal(n - 1, k - 1) + pascal(n - 1, k)

@main def main(): Unit =
    print(pascal(5, 0))
    print("|")
    print(pascal(5, 2))
    print("|")
    print(pascal(6, 3))
' \
"" \
"1|10|20"

# 30. Dělení typu Double nulou (10.0 / 0.0) – musí také skončit běhovou chybou 57
run_runtime_err "rt57_div_zero_double" \
'import ifj26.*

@main def main(): Unit =
    val x = 10.0 / 0.0
' \
57

echo ""
echo "=== 3F. KOMPLEXNI KONTROLA CELE FUNKCIONALITY PREKLADACE ==="

# 31. Prvočíselný rozklad čísla (kombinace while, if-else, celočíselného dělení a formátování výstupu)
run_valid "31_prime_factorization" \
'import ifj26.*

def printFactors(n: Int): Unit =
    var num = n
    var d = 2
    var first = 1
    while num > 1 do
        if (num / d) * d == num then
            if first == 0 then
                print("*")
            else
                first = 0
            print(d)
            num = num / d
        else
            d = d + 1

@main def main(): Unit =
    // 360 = 2*2*2*3*3*5, 97 = prvocislo
    printFactors(360)
    print("|")
    printFactors(97)
' \
"" \
"2*2*2*3*3*5|97"

# 32. Odvození typu proměnných (val/var bez explicitní anotace) přes Int, Double, String a Unit
run_valid "32_local_var_type_inference" \
'import ifj26.*

@main def main(): Unit =
    val a = 10
    var b = a + 2.5
    val c = "hodnota="
    val u = ()
    b = b * 2
    print(c)
    print(toInt(b))
    print("|")
    print(toStr(u))
' \
"" \
"hodnota=25|()"

# 33. Vnořené cykly while (násobilka / součet matice) – kontrola unikátních návěští a DEFVAR pre-passu
run_valid "33_nested_while_loops" \
'import ifj26.*

@main def main(): Unit =
    var i = 1
    var total = 0
    while i <= 4 do
        var j = 1
        var rowSum = 0
        while j <= 3 do
            val prod = i * j
            rowSum = rowSum + prod
            j = j + 1
        total = total + rowSum
        i = i + 1
    // (1+2+3) * (1+2+3+4) = 6 * 10 = 60
    print(total)
' \
"" \
"60"

# 34. Funkce s mnoha parametry (6 parametrů smíšených typů Int, Double, String)
run_valid "34_many_parameters_mixed_types" \
'import ifj26.*

def formatRecord(id: Int, prefix: String, w1: Double, w2: Int, suffix: String, active: Int): String =
    if active != 0 then
        val sum = toInt(w1 + w2)
        return prefix + toStr(id) + ":" + toStr(sum) + suffix
    else
        return "INACTIVE"

@main def main(): Unit =
    print(formatRecord(7, "ID_", 12.7, 8, "!", 1))
    print("|")
    print(formatRecord(8, "ID_", 5.0, 2, "!", 0))
' \
"" \
"ID_7:20!|INACTIVE"

# 35. Vícenásobné vnoření řídicích struktur a prázdný cyklus while (tělo obsahuje jen ())
run_valid "35_empty_while_and_deep_control" \
'import ifj26.*

@main def main(): Unit =
    var x = 0
    while x < 0 do
        ()
    if x == 0 then
        if 10 > 5 then
            if "a" < "b" then
                x = 42
            else
                x = -1
        else
            x = -2
    else
        x = -3
    print(x)
' \
"" \
"42"

# 36. Víceřádkový řetězec se speciálními znaky (#, ", \, uvozovky) a odřádkováním
run_valid "36_multiline_string_special_chars" \
'import ifj26.*

@main def main(): Unit =
    val text = """Radek 1: "uvozovky" a #mrizka
Radek 2: konec"""
    print(strLength(text))
    print("|")
    print(subStr(text, 9, 19))
' \
"" \
"44|\"uvozovky\""

# 37. Kontrola toStr() nad všemi základními typy (Int, Double, String, Unit)
run_valid "37_tostr_all_types" \
'import ifj26.*

@main def main(): Unit =
    val sInt = toStr(-42)
    val sDbl = toStr(3.5)
    val sStr = toStr("abc")
    val sUnit = toStr(())
    print(sInt)
    print("|")
    print(sDbl)
    print("|")
    print(sStr)
    print("|")
    print(sUnit)
' \
"" \
"-42|3.50|abc|()"

# 38. Lexikální chyba 1: Neukončený blokový komentář /* ... EOF
run_compile_err "err17_unterminated_block_comment" \
'import ifj26.*
@main def main(): Unit =
    /* Tento komentar nema konec
    print(1)
' 1

# 39. Syntaktická chyba 2: Prázdné tělo funkce / bloku bez příkazu
run_compile_err "err18_empty_function_body" \
'import ifj26.*
def emptyFunc(): Unit =

@main def main(): Unit =
    emptyFunc()
' 2

# 40. Sémantická chyba 3: Redefinice uživatelské funkce se stejným jménem
run_compile_err "err19_redef_function" \
'import ifj26.*
def helper(): Int = 1
def helper(): Int = 2
@main def main(): Unit =
    print(helper())
' 4

# 41. Sémantická chyba 3: Redefinice vestavěné funkce (např. def print)
run_compile_err "err20_redef_builtin" \
'import ifj26.*
def print(x: Int): Unit =
    ()
@main def main(): Unit =
    print(1)
' 4

# 42. Sémantická chyba 3: Použití neinicializované / neexistující proměnné ve výrazu
run_compile_err "err21_undef_variable" \
'import ifj26.*
@main def main(): Unit =
    val x = y + 1
' 3

# 43. Sémantická chyba 4: Kolize názvu lokální proměnné s názvem parametru v téže funkci
run_valid "err22_var_collides_with_param" \
'import ifj26.*
def test(a: Int): Int =
    val a = 10
    return a
@main def main(): Unit =
    print(test(5))
' "" 10

# 44. Sémantická chyba 5: Nesprávný návratový typ (funkce deklarovaná jako Int vrací String)
run_compile_err "err23_wrong_return_type" \
'import ifj26.*
def getNum(): Int =
    return "text"
@main def main(): Unit =
    val x = getNum()
' 6

# 45. Sémantická chyba 5: Návrat bez hodnoty (return) ve funkci s návratovým typem Int
run_compile_err "err24_empty_return_in_non_unit" \
'import ifj26.*
def getNum(): Int =
    return
@main def main(): Unit =
    val x = getNum()
' 6

# 46. Sémantická chyba 6: Použití typu Unit v aritmetické operaci
run_compile_err "err25_unit_in_arithmetic" \
'import ifj26.*
@main def main(): Unit =
    val x = () + 1
' 6

# 47. Běhová chyba 40: V subStr je start > end (např. subStr("abcdef", 4, 2))
run_runtime_err "rt40_substr_start_gt_end" \
'import ifj26.*
@main def main(): Unit =
    val s = subStr("abcdef", 4, 2)
' 40

echo ""
echo "=== 3G. HRANICNI PRIPADY SPECIFIKACE IFJ26 ==="

# 48. Hanojské věže (rekurze s 3 parametry, bez návratové hodnoty - Unit, jen vedlejší efekty print)
run_valid "48_hanoi_towers_unit_rec" \
'import ifj26.*

def hanoi(n: Int, from: String, to: String, aux: String): Unit =
    if n == 1 then
        print(from)
        print("->")
        print(to)
        print(" ")
    else
        hanoi(n - 1, from, aux, to)
        print(from)
        print("->")
        print(to)
        print(" ")
        hanoi(n - 1, aux, to, from)

@main def main(): Unit =
    hanoi(3, "A", "C", "B")
' \
"" \
"A->C A->B C->B A->C B->A B->C A->C "

# 49. Sémantická chyba 6: Tělo funkce vracející Int nemůže v základu končit if-else bez return (vyžaduje CONTROL)
run_compile_err "err31_if_implicit_return_base" \
'import ifj26.*

def maxInt(a: Int, b: Int): Int =
    if a >= b then
        a
    else
        b

@main def main(): Unit =
    print(maxInt(12, 7))
' 6

# 50. Kombinace vnořených bloků, shadowing v obou větvích if i else se stejným jménem proměnné
run_valid "50_shadowing_in_both_if_branches" \
'import ifj26.*

@main def main(): Unit =
    val x = "outer"
    if 1 == 1 then
        var x = 100
        x = x + 23
        print(x)
    else
        var x = 999
        print(x)
    print("|")
    if 1 == 2 then
        var x = 111
        print(x)
    else
        var x = 222
        print(x)
    print("|")
    print(x)
' \
"" \
"123|222|outer"

# 51. Řetězcové literály obsahující komentářové sekvence (// a /* */ nesmí uvnitř "" začít komentář)
run_valid "51_comment_tokens_inside_strings" \
'import ifj26.*

@main def main(): Unit =
    val s1 = "http://fit.vut.cz"
    val s2 = "/* toto neni komentar */"
    val s3 = """viceradkovy // a /* uvnitr */"""
    print(s1)
    print("|")
    print(s2)
    print("|")
    print(strLength(s3))
' \
"" \
"http://fit.vut.cz|/* toto neni komentar */|29"

# 52. Čtení ze vstupu až do EOF (readLine po vyčerpání vstupu musí vrátit prázdný řetězec "")
run_valid "52_readline_until_eof" \
'import ifj26.*

@main def main(): Unit =
    val l1 = readLine()
    val l2 = readLine()
    val l3 = readLine()
    print(strLength(l1))
    print("|")
    print(strLength(l2))
    print("|")
    print(strLength(l3))
' \
"prvni\ndruhy" \
"6|5|0"

# 53. Binární převod čísla na řetězec (iterativní dělení 2 + konkatenace zleva)
run_valid "53_int_to_binary_string" \
'import ifj26.*

def toBinary(n: Int): String =
    if n == 0 then
        return "0"
    else
        ()
    var num = n
    var bits = ""
    while num > 0 do
        val rem = num - (num / 2) * 2
        bits = toStr(rem) + bits
        num = num / 2
    return bits

@main def main(): Unit =
    print(toBinary(0))
    print("|")
    print(toBinary(13))
    print("|")
    print(toBinary(255))
' \
"" \
"0|1101|11111111"

# 54. Sémantická chyba 4: Více než jedna funkce označená @main (§2 specifikace -> chyba 4)
run_compile_err "err26_multiple_mains" \
'import ifj26.*

@main def firstMain(): Unit =
    print(1)

@main def secondMain(): Unit =
    print(2)
' 4

# 55. Sémantická chyba 5: @main funkce s parametry (§2 specifikace -> chyba 5)
run_compile_err "err27_main_with_params" \
'import ifj26.*

@main def main(x: Int): Unit =
    print(x)
' 5

# 56. Sémantická chyba 6: @main funkce s jiným návratovým typem než Unit (§2 specifikace -> chyba 6)
run_compile_err "err28_main_non_unit_return" \
'import ifj26.*

@main def main(): Int =
    return 0
' 6

# 57. Sémantická chyba 6: Podmínka v if nebo while není relační výraz (např. Int místo Bool)
run_compile_err "err29_non_bool_condition_if" \
'import ifj26.*

@main def main(): Unit =
    if 1 then
        print(1)
    else
        print(0)
' 6

# 58. Sémantická chyba 6: Použití operátoru < nebo > nad typem Unit
run_compile_err "err30_relational_unit_lt" \
'import ifj26.*

@main def main(): Unit =
    if () < () then
        print(1)
    else
        print(0)
' 6

# 59. Běhová chyba 58: Záporná hodnota v chr(-1)
run_runtime_err "rt58_chr_negative" \
'import ifj26.*

@main def main(): Unit =
    val c = chr(-1)
' 58

echo ""
echo "=== 3H. KOMPLETNI MATICE BEHOVE CHYBY 40 (SUBSTR) ==="

# 1. Podmínka: start < 0 (záporný počáteční index)
run_runtime_err "rt40_01_start_negative" \
'import ifj26.*

@main def main(): Unit =
    val s = subStr("IFJ2026", -1, 3)
' 40

# 2. Podmínka: end < 0 (záporný koncový index)
run_runtime_err "rt40_02_end_negative" \
'import ifj26.*

@main def main(): Unit =
    val s = subStr("IFJ2026", 0, -1)
' 40

# 3. Podmínka: start > end (počáteční index větší než koncový)
run_runtime_err "rt40_03_start_gt_end" \
'import ifj26.*

@main def main(): Unit =
    val s = subStr("IFJ2026", 4, 3)
' 40

# 4. Podmínka: start >= strLength(value) – hraniční případ start == strLength(value)
run_runtime_err "rt40_04_start_eq_length" \
'import ifj26.*

@main def main(): Unit =
    // "abcd" ma delku 4, indexy jsou 0..3 -> start = 4 musi hodit 40
    val s = subStr("abcd", 4, 4)
' 40

# 5. Podmínka: start >= strLength(value) – ostrá nerovnost start > strLength(value)
run_runtime_err "rt40_05_start_gt_length" \
'import ifj26.*

@main def main(): Unit =
    val s = subStr("abcd", 10, 12)
' 40

# 6. Podmínka: end > strLength(value) (koncový index přesahuje délku řetězce o 1)
run_runtime_err "rt40_06_end_gt_length" \
'import ifj26.*

@main def main(): Unit =
    // "abcd" ma delku 4 -> end = 4 je platne, end = 5 musi hodit 40
    val s = subStr("abcd", 1, 5)
' 40

# 7. Hraniční případ: prázdný řetězec "" s indexy (0, 0) -> start == 0 == strLength("") -> chyba 40
run_runtime_err "rt40_07_empty_string_zero_bounds" \
'import ifj26.*

@main def main(): Unit =
    val s = subStr("", 0, 0)
' 40

# 8. Dynamický výpočet indexů za běhu (přes funkce a aritmetiku – nelze rozhodnout při překladu)
run_runtime_err "rt40_08_dynamic_expr_bounds" \
'import ifj26.*

def getOffset(x: Int): Int = x * 2 + 2

@main def main(): Unit =
    val base = "prekladac"
    val len = strLength(base)
    val s = subStr(base, 2, getOffset(len / 2))
' 40

# 9. Běhová chyba 40 uvnitř cyklu while při postupném posouvání okna subStr
run_runtime_err "rt40_09_loop_sliding_window_overflow" \
'import ifj26.*

@main def main(): Unit =
    val text = "VUT"
    var i = 0
    while i <= strLength(text) do
        val ch = subStr(text, i, i + 1)
        i = i + 1
' 40

echo ""
echo "=== 3I. KOMPLEXNI ZATEZOVE TESTY (EXPR.C, LEXER, SEMANTIKA, CODEGEN) ==="

# 1. EXPR.C: Hluboké zanoření závorek, řetězení unárních minusů (---x), smíšené priority a konverze Int -> Double
run_valid "60_expr_deep_precedence_and_unary" \
'import ifj26.*

def neg(x: Int): Int = -x

@main def main(): Unit =
    val a = 2
    val b = 3
    val c = 4
    // ---a = -2; -(-b * c) = 12; ((10 - 3 - 2) * 2) = 10; 24 / 6 / 2 = 2
    val r1 = ---a + -(-b * c) - ((10 - 3 - 2) * 2) + (24 / 6 / 2)
    // Kombinace unárního minusu na funkci, Double konverze a dělení
    val r2 = (-neg(5) + 2.5) * 2 - (10.0 / 4)
    print(r1)
    print("|")
    print(toInt(r2 * 10))
' \
"" \
"2|125"

# 2. EXPR.C + FUNEXP: Víceúrovňové vnoření volání funkcí jako argumentů s aritmetikou uvnitř
run_valid "61_expr_funexp_deep_nesting" \
'import ifj26.*

def f(x: Int, y: Int): Int = x * 10 + y

def g(z: Int): Int = z + 1

@main def main(): Unit =
    val res = f(g(1 + 2 * 3) - g(0), f(2, g(4)) / 5 + strLength(subStr("abcdef", 1 + 1, 2 * 3)))
    // g(7) - g(0) = 8 - 1 = 7
    // f(2, 5) / 5 + strLength(subStr("abcdef", 2, 6)) = 25 / 5 + 4 = 5 + 4 = 9
    // f(7, 9) = 79
    print(res)
' \
"" \
"79"

# 3. EXPR.C + CODEGEN: Komplexní podmínky v if/while kombinující aritmetiku, konkatenaci a volání funkcí
run_valid "62_expr_complex_conditions" \
'import ifj26.*

def norm(x: Int): Int =
    if x < 0 then
        return -x
    else
        return x

@main def main(): Unit =
    var i = -3
    var hits = 0
    while (norm(i) * 2 + 1) <= 7 do
        if ("v" + toStr(norm(i))) != "v2" then
            if (i + 3) * 2 >= norm(i) then
                hits = hits + 1
            else
                ()
        else
            ()
        i = i + 1
    // i = -3: norm=3, 7<=7 (ok), "v3"!="v2", 0>=3 (ne)
    // i = -2: norm=2, 5<=7 (ok), "v2"=="v2" (preskoci)
    // i = -1: norm=1, 3<=7 (ok), "v1"!="v2", 4>=1 (hits=1)
    // i =  0: norm=0, 1<=7 (ok), "v0"!="v2", 6>=0 (hits=2)
    // i =  1: norm=1, 3<=7 (ok), "v1"!="v2", 8>=1 (hits=3)
    // i =  2: norm=2, 5<=7 (ok), "v2"=="v2" (preskoci)
    // i =  3: norm=3, 7<=7 (ok), "v3"!="v2", 12>=3 (hits=4)
    print(hits)
' \
"" \
"4"

# 4. SEMANTIKA + CODEGEN: Předávání a vracení typu Unit (parametr Unit, proměnná Unit, porovnání () == ())
run_valid "63_unit_values_and_params" \
'import ifj26.*

def consumeUnit(u: Unit, tag: String): Unit =
    val copy = u
    if copy == () then
        print(tag)
        print(toStr(copy))
    else
        print("ERR")

def produceUnit(): Unit =
    val x = 1 + 2

@main def main(): Unit =
    val u1 = produceUnit()
    consumeUnit(u1, "U:")
    print("|")
    consumeUnit((), "V:")
' \
"" \
"U:()|V:()"

# 5. LEXER + PARSER: Víceřádkové výrazy v podmínce if a while se správným odsazením uvnitř závorek
run_valid "64_multiline_conditions_indent" \
'import ifj26.*

@main def main(): Unit =
    var x = 1
    while (
        x < 5
        ) do
        if (
            (x * 2) == 4
            ) then
            print("FOUR|")
        else
            ()
        x = x + 1
    print(x)
' \
"" \
"FOUR|5"

# 6. EXPR.C (Chyba 2): Neuzavřená závorka uvnitř argumentu volání funkce
run_compile_err "err32_expr_unclosed_paren_in_call" \
'import ifj26.*

def add(a: Int, b: Int): Int = a + b

@main def main(): Unit =
    val x = add((1 + 2 * 3, 4)
' 2

# 7. EXPR.C (Chyba 2): Přebývající uzavírací závorka ve výrazu
run_compile_err "err33_expr_extra_rparen" \
'import ifj26.*

@main def main(): Unit =
    val x = (1 + 2) * 3)
' 2

# 8. EXPR.C (Chyba 2): Prázdný argument při volání funkce f(1, )
run_compile_err "err34_expr_trailing_comma_in_call" \
'import ifj26.*

def add(a: Int, b: Int): Int = a + b

@main def main(): Unit =
    val x = add(1, )
' 2

# 9. EXPR.C (Chyba 2): Binární operátor bez pravého operandu před koncem řádku
run_compile_err "err35_expr_dangling_operator" \
'import ifj26.*

@main def main(): Unit =
    val x = (10 + 20) *
' 2

# 10. EXPR.C (Chyba 2): Řetězení operátorů rovnosti (a == b == c)
run_compile_err "err36_expr_chained_equality" \
'import ifj26.*

@main def main(): Unit =
    if 1 == 1 == 1 then
        print(1)
    else
        print(0)
' 2

# 11. LEXER (Chyba 1): Token na stejném řádku za víceřádkovým blokovým komentářem
run_compile_err "err37_lex_token_after_multiline_comment" \
'import ifj26.*

@main def main(): Unit =
    /* radek 1
       radek 2 */ val x = 1
' 1

# 12. LEXER (Chyba 1): Špatné odsazení uvnitř závorek (řádek uvnitř ( ) není odsazen víc než začátek příkazu)
run_compile_err "err38_lex_bad_paren_indent" \
'import ifj26.*

@main def main(): Unit =
    val x = (
    1 + 2
    )
' 1

# 13. SEMANTIKA (Chyba 6): Unární minus aplikované na řetězec nebo Unit
run_compile_err "err39_sem_unary_minus_on_string" \
'import ifj26.*

@main def main(): Unit =
    val x = -"ahoj"
' 6

# 14. BOOLTHEN: Odvození návratového typu Boolean z výrazu s relačním operátorem
run_valid "40_sem_inferred_bool_return" \
'import ifj26.*

def isPositive(x: Int) = x > 0

@main def main(): Unit =
    val b = isPositive(5)
    print(b)
' \
"" \
"true"

# 15. SEMANTIKA (Chyba 5): Předání hodnoty typu Unit jako argumentu pro Int parametr
run_compile_err "err41_sem_unit_passed_to_int" \
'import ifj26.*

def inc(x: Int): Int = x + 1

@main def main(): Unit =
    val y = inc(())
' 5

echo ""
echo "=== 3J. OBJEKTIVNI HODNOTICI SCENARE PODLE SPECIFIKACE IFJ26 ==="

# 1. Rekurzivní prohledávání / výpočet po číslicích (reverze čísla a součet cifer)
run_valid "65_obj_digit_manipulation" \
'import ifj26.*

def reverseInt(n: Int): Int =
    var num = n
    var rev = 0
    while num > 0 do
        val digit = num - (num / 10) * 10
        rev = rev * 10 + digit
        num = num / 10
    return rev

def digitSum(n: Int): Int =
    if n == 0 then
        return 0
    else
        val last = n - (n / 10) * 10
        return last + digitSum(n / 10)

@main def main(): Unit =
    val x = 123450
    print(reverseInt(x))
    print("|")
    print(digitSum(x))
' \
"" \
"54321|15"

# 2. Čtení hodnot přes readInt() a readDouble() (každá hodnota na vlastním řádku dle §4)
run_valid "66_obj_multiple_reads_same_line" \
'import ifj26.*

@main def main(): Unit =
    val a = readInt()
    val b = readInt()
    val c = readDouble()
    val res = (a + b) * c
    print(toInt(res))
' \
"10\n20\n2.5\n" \
"75"

# 3. Vícenásobná konkatenace řetězců s prázdnými řetězci a řídicími znaky
run_valid "67_obj_string_concat_edge_cases" \
'import ifj26.*

@main def main(): Unit =
    val empty = ""
    val a = empty + "A" + empty + "B" + empty
    val b = "C" + "\\n" + "D" + "\\t" + "E"
    val full = a + ":" + b
    print(strLength(full))
    print("|")
    print(subStr(full, 0, 3))
' \
"" \
"8|AB:"

# 4. Překrytí (shadowing) proměnné v inicializátoru téže proměnné: val x = x + 1
# Specifikace §2.2: nová proměnná je viditelná až po dokončení své definice
run_valid "68_obj_shadowing_self_init" \
'import ifj26.*

@main def main(): Unit =
    val x = 10
    if x == 10 then
        val x = x + 5
        print(x)
    else
        ()
    print("|")
    print(x)
' \
"" \
"15|10"

# 5. Předání návratové hodnoty jedné funkce přímo jako argument jiné (bez uložení do proměnné)
run_valid "69_obj_chained_calls_and_conversions" \
'import ifj26.*

def half(x: Double): Double = x / 2

def triple(x: Int): Int = x * 3

@main def main(): Unit =
    // triple(5) = 15 (Int) -> implicitne Double -> half(15.0) = 7.5 -> toInt = 7
    print(toInt(half(triple(5))))
' \
"" \
"7"

# 6. Prázdný program obsahující pouze prolog a prázdnou funkci @main
run_valid "70_obj_minimal_empty_main" \
'import ifj26.*

@main def main(): Unit =
    ()
' \
"" \
""

# 7. Více mezer a komentáře uvnitř prologu import ifj26.* (podle §2 jsou povoleny libovolné bílé znaky mezi tokeny)
run_valid "71_obj_prolog_whitespace" \
'    import     ifj26  .  *   // komentar za prologem

@main
def main(): Unit =
    print("OK")
' \
"" \
"OK"

# 8. Lexikální chyba 1: Podtržítko na začátku nebo konci číselného literálu (100_ nebo 1__0 je chyba, 1__0 podle zadání jen mezi číslicemi)
run_compile_err "err42_obj_trailing_underscore_num" \
'import ifj26.*

@main def main(): Unit =
    val x = 100_
' 1

# 9. Lexikální chyba 1: Neukončený víceřádkový řetězec """... EOF
run_compile_err "err43_obj_unterminated_multiline_str" \
'import ifj26.*

@main def main(): Unit =
    val s = """zacatek
    konec bez uvozovek
' 1

# 10. Syntaktická chyba 2: Prázdný soubor (úplně chybí prolog i @main)
run_compile_err "err44_obj_empty_file" \
'' 2

# 11. Syntaktická chyba 2: Duplicitní prolog import ifj26.* (podle §2 smí být uveden právě jednou)
run_compile_err "err45_obj_duplicate_prolog" \
'import ifj26.*
import ifj26.*

@main def main(): Unit =
    print(1)
' 2

# 12. Syntaktická chyba 2: Použití středníku za hlavičkou bloku (např. if cond then; nebo def f() =;)
run_compile_err "err46_obj_semicolon_before_block" \
'import ifj26.*

@main def main(): Unit =
    if 1 == 1 then;
        print(1)
    else
        print(0)
' 2

# 13. Sémantická chyba 3: Použití proměnné v její vlastní inicializaci bez vnější definice (val x = x + 1)
run_compile_err "err47_obj_self_reference_init" \
'import ifj26.*

@main def main(): Unit =
    val x = x + 1
' 3

# 14. Sémantická chyba 3: Proměnná definovaná uvnitř větve if použitá až za blokem if (vypršel scope)
run_compile_err "err48_obj_var_out_of_block_scope" \
'import ifj26.*

@main def main(): Unit =
    if 1 == 1 then
        val secret = 42
    else
        val secret = 43
    print(secret)
' 3

# 15. Sémantická chyba 6: Odvození návratového typu funkce z nekompatibilních větví / nekonzistentní return
run_compile_err "err49_obj_inconsistent_return_types" \
'import ifj26.*

def badFunc(flag: Int): Int =
    if flag == 1 then
        return 10
    else
        return 3.14

@main def main(): Unit =
    ()
' 6

# 16. Sémantická chyba 6: Změna typu proměnné při přiřazení (var x = 5; x = 5.5)
run_compile_err "err50_obj_assign_double_to_inferred_int" \
'import ifj26.*

@main def main(): Unit =
    var x = 5
    x = 5.5
' 6

# 17. Sémantická chyba 6: Relační porovnání dvou hodnot typu Unit pomocí <= nebo >=
run_compile_err "err51_obj_unit_ge_comparison" \
'import ifj26.*

@main def main(): Unit =
    if () >= () then
        print(1)
    else
        print(0)
' 6

# 18. Sémantická chyba 7: Pokus o zápis do proměnné val uvnitř vnořeného cyklu while
run_compile_err "err52_obj_assign_val_in_while" \
'import ifj26.*

@main def main(): Unit =
    val limit = 5
    var i = 0
    while i < limit do
        limit = limit - 1
        i = i + 1
' 7


echo ""
echo "=== 3K. DOPLNKOVE HRANICNI VALID A FAIL SCENARE ==="

# 1. Zahazování návratové hodnoty funkcí na samostatném řádku + _identifikátory + exponenty se znaménkem
run_valid "72_discard_ret_and_underscore_ident" \
'import ifj26.*

def _helper(_x: Int): Int =
    return _x * 2

@main def main(): Unit =
    _helper(10)
    subStr("abcdef", 1, 3)
    val _zero = 0
    val _exp = 2.5e-1 + 1.5e+1
    print(_zero)
    print("|")
    print(toInt(_exp * 100))
' \
"" \
"0|1525"

# 2. Prázdný return ve funkci typu Unit + EOF hned za // komentářem bez \n
run_valid "73_unit_empty_return_and_eof_comment" \
'import ifj26.*

def earlyUnit(flag: Int): Unit =
    if flag == 1 then
        print("A")
        return
    else
        ()
    print("B")

@main def main(): Unit =
    earlyUnit(1)
    print("|")
    earlyUnit(0)
// komentar na konci souboru bez odradkovani' \
"" \
"A|B"

# 7. Návrat hodnoty z funkce deklarované jako Unit by mel byt validní výraz za return se vyhodnotí a zahodí
run_valid "74_return_value_in_unit_func" \
'import ifj26.*
def f(): Unit =
    return 42
@main def main(): Unit =
    f()
' "" ""

# 3. Chyba 1: Neplatná escape sekvence v řetězci
run_compile_err "err53_bad_escape_seq" \
'import ifj26.*
@main def main(): Unit =
    val s = "ahoj\qsvete"
' 1

# 4. Chyba 2: Příkaz na nejvyšší úrovni mimo funkci
run_compile_err "err54_stmt_at_top_level" \
'import ifj26.*
val x = 10
@main def main(): Unit =
    print(x)
' 2

# 5. Chyba 4: Duplicitní jméno formálního parametru funkce
run_compile_err "err55_duplicate_param_names" \
'import ifj26.*
def f(a: Int, a: Int): Int = a
@main def main(): Unit =
    print(f(1, 2))
' 4

# 6. Chyba 5: Špatný počet argumentů u vestavěné funkce (print / strLength)
run_compile_err "err56_builtin_bad_arg_count" \
'import ifj26.*
@main def main(): Unit =
    print("a", "b")
' 5

# 8. Chyba 6: Porovnání nekompatibilních typů (Int == String)
run_compile_err "err58_compare_int_and_string" \
'import ifj26.*
@main def main(): Unit =
    if 5 == "5" then
        print(1)
    else
        print(0)
' 6

echo ""
echo "=== 3L. DALSI KOMPLEXNI A HRANICNI TESTY SPECIFIKACE & FUNEXP ==="

# 1. FUNEXP: Vnořené volání funkcí s vedlejšími efekty v podmínce if a while (pořadí zleva doprava)
run_valid "74_funexp_eval_order_in_conditions" \
'import ifj26.*

def trace(tag: String, value: Int): Int =
    print(tag)
    return value

@main def main(): Unit =
    if trace("A", 2) + trace("B", 3) == trace("C", 5) then
        print("|OK|")
    else
        print("|ERR|")
    var i = 0
    while trace("W", i) < trace("L", 2) do
        i = i + 1
' \
"" \
"ABC|OK|WLWLWL"

# 2. Řetězce s escapovaným zpětným lomítkem před uvozovkou ("\\") a komentáře za then/else/do
run_valid "75_escaped_backslash_before_quote_and_comments" \
'import ifj26.*

@main def main(): Unit =
    val slash = "\\\\"
    print(strLength(slash))
    print("|")
    print(slash)
    print("|")
    if 1 == 1 then // komentar za then
        /* blokovy komentar uvnitr bloku */
        print("T")
    else // komentar za else
        print("F")
' \
"" \
'1|\|T'

# 3. Sémantika proměnných: proměnná ve vnitřním bloku nemá vliv na stejnojmennou proměnnou v paralelním bloku
run_valid "76_sibling_blocks_independent_vars" \
'import ifj26.*

@main def main(): Unit =
    var flag = 1
    if flag == 1 then
        val temp = "prvni"
        print(temp)
    else
        val temp = 12345
        print(temp)
    print("|")
    while flag > 0 do
        val temp = 9.5
        print(toInt(temp * 2))
        flag = 0
' \
"" \
"prvni|19"

# 4. Vestavěné funkce: okrajové hodnoty toInt() (záporná desetinná čísla, nulová desetinná část)
run_valid "77_toint_truncation_edge_cases" \
'import ifj26.*

@main def main(): Unit =
    print(toInt(3.99))
    print("|")
    print(toInt(-3.99))
    print("|")
    print(toInt(-0.0))
' \
"" \
"3|-3|0"

# 5. Lexikální chyba 1: Neznámý znak mimo řetězec (např. $ nebo ?)
run_compile_err "err66_lex_illegal_character" \
'import ifj26.*
@main def main(): Unit =
    val x = 10 $ 2
' 1

# 6. Lexikální chyba 1: Tabulátor uvnitř odsazení na vnořeném řádku
run_compile_err "err67_lex_tab_in_nested_indent" \
'import ifj26.*
@main def main(): Unit =
    if 1 == 1 then
    	print(1)
    else
        print(0)
' 1

# 7. Syntaktická chyba 2: Logický řádek začínající binárním operátorem (§1.2)
run_compile_err "err68_syntax_line_starting_with_operator" \
'import ifj26.*
@main def main(): Unit =
    val x = 10
        + 5
' 2

# 8. Syntaktická chyba 2: Chybějící klíčové slovo do u cyklu while (§2.5)
run_compile_err "err69_syntax_while_missing_do" \
'import ifj26.*
@main def main(): Unit =
    var i = 0
    while i < 5
        i = i + 1
' 2

# 9. BOOLTHEN: Větev else u příkazu if je nepovinná
run_valid "70_if_without_else" \
'import ifj26.*
@main def main(): Unit =
    if 1 == 1 then
        print(1)
    if 1 == 2 then
        print(2)
' \
"" \
"1"

# 10. Sémantická chyba 3: Proměnná definovaná uvnitř těla cyklu while použitá až za cyklem
run_compile_err "err71_sem_while_var_out_of_scope" \
'import ifj26.*
@main def main(): Unit =
    var i = 0
    while i < 1 do
        val insideWhile = 99
        i = i + 1
    print(insideWhile)
' 3

# 11. Sémantická chyba 4: Redefinice funkce s odlišnými parametry (přetěžování funkcí není v IFJ26 povoleno)
run_compile_err "err72_sem_function_overloading_forbidden" \
'import ifj26.*
def compute(a: Int): Int = a
def compute(a: Int, b: Int): Int = a + b
@main def main(): Unit =
    print(compute(1))
' 4

# 12. Sémantická chyba 5: Volání funkce s méně argumenty než je parametrů
run_compile_err "err73_sem_too_few_arguments" \
'import ifj26.*
def sum3(a: Int, b: Int, c: Int): Int = a + b + c
@main def main(): Unit =
    print(sum3(1, 2))
' 5

# 13. Sémantická chyba 6: Použití funkce typu Unit uvnitř aritmetického výrazu (FUNEXP)
run_compile_err "err74_funexp_unit_func_in_arith" \
'import ifj26.*
def doNothing(): Unit =
    ()
@main def main(): Unit =
    val x = doNothing() + 10
' 6

# 14. Sémantická chyba 6: Inicializace proměnné typu Double hodnotou typu String
run_compile_err "err75_sem_string_to_double_init" \
'import ifj26.*
@main def main(): Unit =
    val d: Double = "3.14"
' 6

# 15. Běhová chyba 57: Dělení nulou získanou z návratové hodnoty funkce (FUNEXP)
run_runtime_err "rt57_funexp_div_by_func_zero" \
'import ifj26.*
def getZero(): Int = 0
@main def main(): Unit =
    val x = 100 / getZero()
' 57

echo ""
echo "=== 3M. SPECIFIKACE CISELNYCH LITERALU A EXPONENTU (FORUM) ==="

# 1. Platné literály: více podtržítek za sebou (1___2, 1.2__3, 1e1__2) a úvodní nuly v exponentu (2e001, 2e-001)
run_valid "78_num_literals_underscores_and_exp_zeros" \
'import ifj26.*

@main def main(): Unit =
    val a = 1___2
    val b = 1.2__3
    val c = 1e1__2
    val d = 2e001
    val e = 2e-001
    // a = 12, b = 1.23, c = 1000000000000.0 (1e12), d = 20.0, e = 0.2
    // b + d + e = 1.23 + 20.0 + 0.2 = 21.43 -> * 100 = 2143
    print(a)
    print("|")
    print(toInt((b + d + e) * 100))
    print("|")
    if c == 1000000000000.0 then
        print("OK")
    else
        print("ERR")
' \
"" \
"12|2143|OK"

# 2. Neplatný literál: desetinná tečka v exponentu (2e0.01) -> lexikální chyba 1
run_compile_err "err76_double_dot_in_exponent" \
'import ifj26.*

@main def main(): Unit =
    val x = 2e0.01
' 1

# 3. Neplatný literál: podtržítko hned za desetinnou tečkou nebo před ní (1._2 / 1_.2) -> chyba 1
run_compile_err "err77_underscore_adjacent_to_dot" \
'import ifj26.*

@main def main(): Unit =
    val x = 1._2
' 1

# 4. Neplatný literál: podtržítko na konci exponentu (2e10_) -> chyba 1
run_compile_err "err78_trailing_underscore_in_exponent" \
'import ifj26.*

@main def main(): Unit =
    val x = 2e10_
' 1

echo ""
echo "=== EXT 4: FUNEXP (FUNKCE VE VYRAZECH) ==="

run_valid "ext_funexp_01_expr_and_args" \
'import ifj26.*

def mul2(x: Int): Int = x * 2

def add(a: Int, b: Int): Int = a + b

@main def main(): Unit =
    val res = 2 * mul2(readInt() + 1) + add(mul2(3), 10 / 2)
    print(res)
    print("|")
    print(toStr(res + strLength(subStr("abcd", 1, 3))))
' \
"4\n" \
"31|33"

run_valid "ext_funexp_02_left_to_right_eval" \
'import ifj26.*

def logInt(tag: String, v: Int): Int =
    print(tag)
    return v

def sub(a: Int, b: Int): Int = a - b

@main def main(): Unit =
    val r = sub(logInt("L", 10), logInt("R", 3))
    print("|")
    print(r)
' \
"" \
"LR|7"

run_valid "ext_funexp_03_unary_and_double_conv" \
'import ifj26.*

def getInt(x: Int): Int = x + 1

def getStr(): String = "IFJ"

@main def main(): Unit =
    val a = -getInt(4) * 3
    val b = getInt(2) + 1.5
    val c = getStr() + toStr(getInt(25))
    print(a)
    print("|")
    print(toInt(b * 10))
    print("|")
    print(c)
' \
"" \
"-15|45|IFJ26"

run_valid "ext_funexp_04_in_conditions" \
'import ifj26.*

def sq(n: Int): Int = n * n

@main def main(): Unit =
    if sq(3) + sq(4) == sq(5) then
        print("PYTHAGORAS")
    else
        print("ERR")
' \
"" \
"PYTHAGORAS"

run_compile_err "ext_funexp_err_type_mismatch" \
'import ifj26.*

def getText(): String = "abc"

@main def main(): Unit =
    val x = getText() + 10
' 6

echo ""
echo "=== 5. KONTROLA PAMETI (VALGRIND) ==="
if command -v valgrind >/dev/null 2>&1; then
    valgrind --leak-check=full --error-exitcode=99 "$COMPILER" < "$TMP_DIR/04_scope_and_builtins.ifj26" >/dev/null 2>"$TMP_DIR/valgrind.log"
    vg_rc=$?
    if [ $vg_rc -eq 0 ]; then
        echo "[PASS] Valgrind (0 memory leaks, 0 errors)"
        
        PASS=$((PASS + 1))
    else
        echo "[FAIL] Valgrind detekoval chybu nebo memory leak:"
        cat "$TMP_DIR/valgrind.log"
        FAIL=$((FAIL + 1))
    fi
else
    echo "[SKIP] Valgrind neni nainstalovan"
fi



echo ""
echo "========================================"
echo "CELKOVY VYSLEDEK E2E: $PASS PASS, $FAIL FAIL"
echo "========================================"
[ $FAIL -eq 0 ]