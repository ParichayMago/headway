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

Otherwise, after printing the timetable, `headway` checks that the day can be
worked: that trains have time to turn round, that no station has more trains
standing than it has platforms, and that no two trains are on the single line
between passing places at once. It lists anything wrong it finds, as
described below, then ends with a line for each check saying what it looked
at and what it found:

```
Turnrounds: checked 8 trains formed by another, and none leaves too soon
Platforms: checked 5 stations, and none ever has more trains standing than platforms
Single line: checked 3 sections, where trains cross 2 times, and found no clashes
```

### Checking several files at once

```sh
build/headway --check season/*.txt
```

`--check` prints no timetable, only the problems in each file, each line
starting with the file's name, then a line saying how many it found, or
that it found none. A file with mistakes that stop it being read lists them
instead, and a file with no trains, such as a line file the others include,
says there is nothing to check. With more than one file it ends with a count:

```
red.txt: 1T06 leaves Highmoor at 12:32, only 2 minutes after 1T05 arrives there at 12:30 to form it, but railcar trains take 4 minutes to turn round
red.txt: 1 problem found
blue.txt: no problems found
wellsbridge-line.txt: no trains, so there is nothing to check
Checked 3 files: 2 with no problems and 1 with problems
```

`headway --check` exits with 0 if no file has any problems, 1 if any does,
and 2 if any can't be opened, so it can be used in scripts.

### Where trains cross

Under the times at each station where a train crosses another, the working
timetable has a `crosses` row giving the number of the train it crosses
there, in the terminal and in the PDF. A train that crosses more than one
there has a row for each, in the order they get there. Two trains cross at a
station when one is going down and the other up, both run through it rather
than starting or terminating there, and both are there in the same minute,
whether standing or passing:

```
4m 40ch  Millford (loop)      arr      10:14  11:14    12:11  13:44   14:46
                              dep      10:20  11:20    12:13          14:48
                              crosses   2T02   2T04
```

### Checking for clashes on the single line

Trains can pass each other only at stations with a `loop` and at the two
ends of the line. Between those places the line is single, with one token
for each section, so only one train can be in a section at a time, whichever
way it is heading. The token also takes time to hand over from the train
coming out of a section to the next one going in: 2 minutes, unless the file
gives another figure with `handover`. After printing the timetable (or
writing the PDF), `headway` lists every time two trains would be in the same
section at once, or one would go into a section too soon after another came
out of it:

```
red.txt: 2T02 and 2T01 are both between Millford and Kings Barton from 10:16 to 10:18
red.txt: 2T03 enters the section between Millford and Kings Barton at 11:18, the same minute 2T04 leaves it, but the token takes 2 minutes to hand over
Single line: checked 3 sections, where trains cross 1 time, and found 2 clashes
```

The train that is in the section first is named first. A train is in a
section from when it leaves (or passes) the station at one end until it
arrives at (or passes) the other. A train that starts or terminates at a
station without a loop is in the section from when it starts or until it
terminates. If it terminates there and forms another train, it stays in the
section until that train leaves. The handover time applies whichever end of the section each
train uses, so it also keeps a train back from following another into a
section too closely.

Clashes don't stop the timetable being printed, so you can see it while you
put them right.

### Checking turnrounds

On the line for the station where a train terminates, `forms` and a train's
code say which train it goes on to work, as in `Highmoor  forms 2T04`.
When that train goes back the other way, its stock needs time to turn round,
such as a steam engine running round its coaches or a railcar changing ends.
Give the minutes for each set of running times in the line file:

```
turnround  steam    10
turnround  railcar  4
```

After printing the timetable (or writing the PDF), `headway` lists every
train that leaves too soon after the train forming it arrives:

```
red.txt: 1T06 leaves Highmoor at 12:32, only 2 minutes after 1T05 arrives there at 12:30 to form it, but railcar trains take 4 minutes to turn round
Turnrounds: checked 8 trains formed by another, and 1 leaves too soon
```

The turnround used is the one for the arriving train's running times, or,
if it has none named, the one for the train it forms. A train that forms
one going on the same way needs no turnround, but is still listed if it
leaves before the train forming it arrives. Like clashes, these don't stop
the timetable being printed.

### Checking platforms

Give a station's number of platforms with `platforms` on its station line,
as in `station 9m 05ch Highmoor platforms 1`. A station without it has 2
if it has a loop and 1 if not. After printing the timetable (or writing the
PDF), `headway` lists every time more trains are standing at a station than
it has platforms, with the trains and the times:

```
red.txt: Highmoor has 1 platform, but 1R01 (forming 1R02) and 2T09 are standing there at 13:36
Platforms: checked 5 stations, and found 1 time with more trains standing than platforms
```

A train stands at a station from when it arrives until it leaves, counting
both minutes, so a train leaving in the minute another arrives is there
with it. A train that terminates and `forms` another stands there until
that train leaves, and is shown with the train it forms. A train that
terminates without `forms`, or starts without being formed by another, is
taken to go to or come from a siding, so it is only counted for the minute
it arrives or leaves. Trains passing without stopping aren't counted. Like
clashes, these don't stop the timetable being printed.

### Printing as a PDF

```sh
build/headway --pdf red.pdf red.txt
```

This writes the working timetable to `red.pdf` on landscape A4 pages,
ready to print and pin up. It is laid out as a ruled table, with alternate
stations shaded so a train's times are easy to follow across the page.

If a direction has more trains than fit across a page, its table is split
into parts, each repeating the station names. The trains are shared out
evenly between the parts, and each part after the first is marked
"(continued)". Each part leaves out any arr or dep row its own trains have
no times in. Parts follow one another down the page while there is room,
so an ordinary day usually fits on one sheet, with the down trains above the
up. Every page carries the railway's name, the day and a page number.

While the checks find any problems with the day (a turnround too short,
too many trains at a station, or a clash on the single line), every page
of the PDF is stamped "DRAFT – NOT FOR USE" at the top, and its foot says
the timetable is not for use until the problems are put right, giving the
page they're listed on. The problems are listed under the tables, numbered,
going on to further pages if need be, so a sheet with a clash on it can't be
mistaken for a finished one. Once they're all put right, the PDF is printed
without any of this.

The PDF uses the Helvetica font built into every PDF reader. That font
covers English and Western European letters, such as é; any other
characters in station names, labels or headings print as `?`.

## The timetable file

See [examples/sample-day.txt](examples/sample-day.txt) and the
[examples/wellsbridge-line.txt](examples/wellsbridge-line.txt) it includes
for a complete example. Anything after a `#` is a comment, and blank lines
and indentation don't matter.

```
railway Wellsbridge Valley Railway
day Saturday 3 April 2027

station  0m 00ch   Wellsbridge                    platforms 2
station  2m 20ch   Ashcombe Halt          stand 1
station  4m 40ch   Millford        loop   stand 2
station  6m 70ch   Kings Barton    loop   stand 2
station  9m 05ch   Highmoor

running  steam    down  7 6 8 9
running  steam    up    8 8 6 7

turnround steam 10
handover 2

train 2T01 down steam
  Wellsbridge     dep 10:00
  Millford        dep 10:20        # waits to cross 2T02
  Highmoor

train 5T00 down steam label ECS
  Wellsbridge     dep 08:40
  Ashcombe Halt   pass
  Millford        pass
  Kings Barton    pass
  Highmoor

train 1Z90 down label Dining
  Wellsbridge     dep 14:30
  Ashcombe Halt   pass 14:38
  Millford        arr 14:46  dep 14:48
  Kings Barton    pass 14:57
  Highmoor        arr 15:08
```

- `railway` and `day` give the headings printed at the top. Both are optional.
- `station` gives a mileage in miles and chains (`4m 40ch`, `4m40ch` or just
  `9m`), then the station's name. Put `loop` at the end if it has a passing
  loop, `stand` with a number of minutes for how long trains usually
  stand there, and `platforms` with how many trains can stand there at once
  (2 at a station with a loop and 1 at any other if it isn't given). List the stations in order from the up end of the line to the
  down end. The mileages must keep going up, or keep going down, along the
  list.
- `running` gives a name for a set of running times, such as `steam` or
  `railcar`, then `down` or `up`, then the minutes a train takes over each
  stretch between stations. The stretches are listed in the order a train in
  that direction runs over them, so the up times start from the down end of
  the line. Times run from leaving one station to arriving at the next, and a
  train that passes a station without stopping takes the same time.
- `handover` gives the minutes it takes to hand a section's token from a
  train coming out of the section to the next train going into it. It is
  optional, and is 2 if it isn't given. See
  [Checking for clashes on the single line](#checking-for-clashes-on-the-single-line).
- `turnround` gives the name of a set of running times, then the minutes a
  train with them needs where it terminates before it can go back the other
  way as the train it forms. It must be given for any running times used by
  a train that does that. See [Checking turnrounds](#checking-turnrounds).
- `train` gives the train's code and whether it runs `down` (from the first
  station towards the last) or `up`. Next comes the name of its running
  times, if it has them, then `label` and a short label of your own if you
  want one, such as `ECS` or `LE`. The lines after it list stations, one
  per line, in the order the train reaches them. The first is where it
  starts, with a `dep` time, and the last is where it terminates. Add
  `forms` and a train's code to the last one to say which train the stock
  goes on to work, which must start where this one terminates.

Each train's column in the printed timetable is headed by its code, the
name of its running times (such as `steam` or `railcar`) underneath, and
its label under that. A long label wraps between words onto as many lines
as it needs, so it doesn't widen its column beyond its longest word.

Each station has an arr row and a dep row, leaving out either if no train
has a time in it. A passing time goes in the dep row, written with a
stroke, as in `08/35`.

### Keeping the line in a file of its own

The railway's name, stations and running times are the same every day, so
they can go in a file of their own that each day's file includes:

```
include wellsbridge-line.txt
day Saturday 3 April 2027

train 2T01 down steam
  ...
```

`include` reads the named file as if its lines were written in place of the
`include` line. The file is looked for in the same folder as the file that
includes it. `../` goes up a folder, and a name with spaces in it can be put
in double quotes. Included files can include others. When a problem is in an
included file, headway gives that file's name and the line within it.

### Trains with running times worked out

Put the name of the running times after the direction, as in
`train 2T01 down steam`. Give the time the train starts, and list where it
terminates (with `arr` or just its name). headway works out the rest:
the train calls at every station in between, standing for the station's
usual stand.

List a station in between only to change what happens there:

- `dep 10:18` sets when the train leaves, for example when it waits to cross
  another train,
- `stand 4` makes it stand that many minutes instead of the usual,
- `arr 10:15` sets when it arrives, for example to allow extra time on the
  stretch before,
- `pass` makes it run through without stopping. You can give a time, such as
  `pass 12:07`, or leave it to be worked out.

Times that come after a given time are worked out from it. headway reports a
problem if a given arrival or passing time is sooner than the running times
allow.

### Trains typed out in full

For a special, give every station between where the train starts and where
it terminates a time:

- `dep` only where the train starts,
- `arr` only where it terminates,
- `arr` and/or `dep` where it calls, or `arr` with a `stand`,
- `pass` where it runs through without stopping.

You can still name the running times, as in `train 1Z90 down steam`, so
that they're printed under the train's number. headway then checks that none
of the given times is sooner than the running times allow. If a special is
faster than the usual running times, leave the name off. The column then
shows no running times, so use a label to say what the train is.

### Names and times

Station names and the names of running times can be written in any case.
Times use the 24-hour clock and can be written as `09:45`, `9:45`, `09.45`
or `0945`.

Trains in each direction are printed in order of their departure from where
they start, and any trains that depart at the same time appear in the order
they come in the file.
