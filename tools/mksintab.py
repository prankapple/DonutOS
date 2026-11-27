import math, sys
v = [round(math.sin(i * 2 * math.pi / 1024) * 16384) for i in range(1024)]
with open(sys.argv[1], "w") as f:
    f.write("static const short sintab[1024] = {\n")
    for i in range(0, 1024, 12):
        f.write("    " + ", ".join(map(str, v[i:i+12])) + ",\n")
    f.write("};\n")
