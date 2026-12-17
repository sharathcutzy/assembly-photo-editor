# Logisim pixel-processing companion

The photo editor's arithmetic can be demonstrated in Logisim-evolution. This companion implements two exact filters with built-in digital components and runs them on pixels loaded from a BMP. The Windows editor supplies the complete editing interface, selection, history and native BMP dialogs. The circuit shows the pixel datapath used by inversion and mean grayscale.

## What the circuit contains

Open **PixelCore.circ** in Logisim-evolution. The R, G and B inputs are 8-bit unsigned values. Three 8-bit NOT gates produce InvR, InvG and InvB. Three zero extenders convert RGB inputs to 10 bits, two 10-bit adders form the sum, and an unsigned divider divides that sum by three. The low eight quotient bits drive Gray. The 10-bit sum can represent the largest input sum, 765, without overflow.

For input (90, 150, 60), the outputs are inversion (165, 105, 195) and Gray 100. The arithmetic matches the desktop app's integer grayscale and inversion rules. Edit the three input pins with the Poke tool and watch the outputs. The circuit remains editable, so each wire, bus width, NOT gate, addition and division can be discussed during evaluation.

**ImageDemo.circ** adds three ROMs and one address input to the same gates and arithmetic. It contains the supplied 64 x 40 landscape, using 2,560 ROM entries per channel. A 12-bit address input lets Logisim enumerate 4,096 addresses. The exported image uses the first 2,560 outputs in row order. The remaining addresses are zero padding.

## Verified results

The actual Logisim-evolution 5.1.0 simulator passed 4,870 RGB test vectors. They cover black, white, pure channels, the worked example, every byte value in each channel with contrasting neighbours, and 4,096 deterministic random triples.

The BMP workflow decoded Hardware-Input.bmp, placed its RGB bytes into ROMs, ran Logisim's table simulator, parsed the simulator outputs, wrote Hardware-Invert.bmp and Hardware-Grayscale.bmp, and reopened both files. All 2,560 pixels in each export matched an independent reference. The 64 x 40 input is a nearest-neighbour reduction of the team's 801 x 501 sample for a compact teaching demonstration. Evidence includes the simulation table, exact test vectors, simulator results, generated circuit and output BMPs.

## Reproduce on Windows

Install Python with Pillow, Java 21 or later, and download the official Logisim-evolution 5.1.0 JAR. The test run used Eclipse Adoptium OpenJDK 21.0.13.1 and Logisim-evolution 5.1.0. The JAR and Java runtime are external dependencies.

Run this from the logisim folder, supplying your downloaded JAR path. If Java 21 is outside PATH, replace java with its full executable path.

```powershell
python verify_hardware.py --java java --jar C:\Tools\logisim-evolution-5.1.0-all.jar
```

To process another BMP with at most 4,096 pixels, run the following. The script writes an editable circuit, the complete simulator output and both processed BMPs in the selected output folder.

```powershell
python simulate_image.py --java java --jar C:\Tools\logisim-evolution-5.1.0-all.jar --input MyFixture.bmp --output my-output
```

To load the included vectors in the GUI, open PixelCore.circ, choose Simulate then Test Vector, and load evidence/pixel-vectors.txt. The direct automated command is below.

```powershell
java -jar C:\Tools\logisim-evolution-5.1.0-all.jar --no-splash --test-vector PixelCore evidence/pixel-vectors.txt PixelCore.circ
```

The scripts limit images to 4,096 pixels because this truth-table method enumerates every possible address. Larger images would benefit from a clocked address counter and a streaming memory design. A full implementation of selection, history, controls and BMP encoding as hardware would require an additional system design. The provided circuits establish that the project's filter arithmetic works in a digital simulator.

## Primary sources

Logisim-evolution provides digital logic simulation, circuit editing and FPGA-related tools. [Official project README](https://github.com/logisim-evolution/logisim-evolution/blob/v5.1.0/README.md)

The tested release and JAR are available from the official project. The JAR SHA-256 used here is 1f5916bebb792600236127d8de3470ef5fbb1a58b669843e63f4b52a16df48f5. [Version 5.1.0 release](https://github.com/logisim-evolution/logisim-evolution/releases/tag/v5.1.0)

The test-vector format, pin labels, widths, expected values and command-line execution are documented by the project. [Official test-vector documentation](https://github.com/logisim-evolution/logisim-evolution/blob/v5.1.0/docs/test_vector.md)

The Logisim source defines the unsigned divider inputs and quotient, and provides the arithmetic components used by this circuit. [Divider implementation](https://github.com/logisim-evolution/logisim-evolution/blob/v5.1.0/src/main/java/com/cburch/logisim/std/arith/Divider.java)

Java runtimes for Windows can be obtained from Eclipse Adoptium. [Temurin releases](https://adoptium.net/temurin/releases/?version=21&os=windows&arch=x64)
