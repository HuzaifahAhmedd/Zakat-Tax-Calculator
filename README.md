# Zakat & Tax Calculator

Our PF Lab project (1J), made in C++ with raylib.

Enter your monthly salary and savings, and it shows your zakat, income tax and salary after tax. There's also a little character on the side who drops coins into the zakat box when zakat is due.

## How to run

You need raylib installed. On Windows (MinGW):

```
g++ main.cpp -o zakat.exe -lraylib -lopengl32 -lgdi32 -lwinmm
```

On Linux, first delete the two `_stat` lines near the top of the code, then:

```
g++ main.cpp -o zakat -lraylib -lGL -lm -lpthread -ldl -lrt -lX11
```

## Controls

- Tab switches between the two boxes
- Enter (or the Calculate button) shows the results
- S saves them to `receipt.txt`
- Reset clears everything

## How it calculates

Zakat is 2.5% of savings, if savings are PKR 135,000 or more.

Income tax is based on yearly salary (monthly x 12):

- up to 6 lakh: no tax
- 6 to 12 lakh: 5% of the amount above 6 lakh
- 12 to 24 lakh: 30,000 + 10% of the amount above 12 lakh
- above 24 lakh: 150,000 + 15% of the amount above 24 lakh

The nisab and tax rates are fixed in the code, so check the current ones before relying on the result.

## Fonts

Optional: put `Poppins-Regular.ttf` and `Poppins-SemiBold.ttf` in a `fonts` folder. Without them it uses a system font.

---

Made by FASTIANS
