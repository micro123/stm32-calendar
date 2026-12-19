"""Rebuild the month starts from 6tail/lunar-python 1.5.0 (MIT)."""
from datetime import date
from pathlib import Path
from lunar_python import LunarYear, Solar

base = date(2000, 1, 1)
rows = []
for year in range(1999, 2101):
    for month in LunarYear.fromYear(year).getMonths():
        if month.getYear() != year:
            continue
        first = Solar.fromJulianDay(month.getFirstJulianDay())
        start = date(first.getYear(), first.getMonth(), first.getDay())
        rows.append(((start - base).days, year, month.getMonth()))
assert all(b[0] - a[0] in (29, 30) for a, b in zip(rows, rows[1:]))
out = Path(__file__).resolve().parents[1] / 'src' / 'months.inc'
out.write_text(''.join(f'{{{offset}, {year}, {month}}},\n' for offset, year, month in rows))

terms = []
for year in range(2000, 2100):
    days = [day for day in Solar.fromYmd(year, 6, 15).getLunar().getJieQiTable().values()
            if day.getYear() == year]
    assert len(days) == 24 and [d.getMonth() for d in days] == [i//2+1 for i in range(24)]
    terms.append('{' + ','.join(str(day.getDay()) for day in days) + '},\n')
out.with_name('terms.inc').write_text(''.join(terms))
