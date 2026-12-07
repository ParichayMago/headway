Headway: timetable planning for our heritage railway.

`headway` reads a plain text file describing the line and one day's trains,
checks it, and prints the working timetable for that day: down trains first,
then up, with a column per train and the stations down the side.

## Building

You need CMake 3.16 or later and a C++17 compiler. Everything the build
produces goes in the `build` folder at the top of the project.

```sh
cmake -S . -B build
cmake --build build
(cd build && ctest --output-on-failure)
```

With CMake 3.21 or later you can use the presets instead, which also point
IDEs such as CLion and VS Code at `build`:

```sh
cmake --preset default
cmake --build --preset default
ctest --preset default
```

To start again from scratch, delete the `build` folder.

## Running

```sh
build/headway examples/sample-day.txt
```

Use `-` instead of a file name to read from standard input. If the file has
mistakes, `headway` lists each one with its line number and prints no
timetable.

## The timetable file

See [examples/sample-day.txt](examples/sample-day.txt) for a complete
example. Anything after a `#` is a comment, and blank lines and indentation
don't matter.

```
railway Wellsbridge Valley Railway
day Saturday 3 April 2027

station  0m 00ch   Wellsbridge
station  2m 20ch   Ashcombe Halt
station  4m 40ch   Millford        loop
station  6m 70ch   Kings Barton    loop
station  9m 05ch   Highmoor

train 2T01 down
  Wellsbridge     dep 10:00
  Ashcombe Halt   arr 10:08  dep 10:09
  Millford        arr 10:18  dep 10:20
  Kings Barton    arr 10:29  dep 10:30
  Highmoor        arr 10:40
```

- `railway` and `day` give the headings printed at the top. Both are optional.
- `station` gives a mileage in miles and chains (`4m 40ch`, `4m40ch` or just
  `9m`), then the station's name. Put `loop` at the end if it has a passing
  loop. List the stations in order from the up end of the line to the down
  end. The mileages must keep going up, or keep going down, along the list.
- `train` gives the train's code and whether it runs `down` (from the first
  station towards the last) or `up`. The lines after it give the train's
  times, one station per line, in the order it reaches them:
  - `dep` only where the train starts,
  - `arr` only where it terminates,
  - `arr` and/or `dep` where it calls,
  - `pass` where it runs through without stopping.

  Every station between where the train starts and where it terminates needs
  a time. Station names can be written in any case. Times use the 24-hour
  clock and can be written as `09:45`, `9:45`, `09.45` or `0945`.

Trains in each direction are printed in order of their departure from where
they start, and any trains that depart at the same time appear in the order
they come in the file.
