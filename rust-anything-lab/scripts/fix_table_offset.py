#!/usr/bin/env python3
"""Fix table offset: the scorecard table starts at the cursor X left over
from the SameLine() chips row; force a full-width new row before tables."""
p = '/home/z/my-project/rust-anything-lab/cpp/app/src/ui.cpp'
s = open(p).read()

# 1) after the innings chips loop + Dummy, ensure the table begins on a
#    fresh full-width row
s = s.replace('''            if (chip_toggle(("inn" + std::to_string(i)).c_str(), lbl,
                            ui.scorecard_innings == (int)i, CYAN))
                ui.scorecard_innings = (int)i;
        }
        ImGui::Dummy(ImVec2(0, 8));
    }''', '''            if (chip_toggle(("inn" + std::to_string(i)).c_str(), lbl,
                            ui.scorecard_innings == (int)i, CYAN))
                ui.scorecard_innings = (int)i;
        }
        ImGui::Dummy(ImVec2(0, 8));
    }
    // fresh full-width row (SameLine chips leave the cursor mid-row)
    ImGui::Dummy(ImVec2(ImGui::GetContentRegionAvail().x, 0));''')

# 2) every text() call inside tables must advance the cursor properly:
#    text() already Dummys, but inside a table cell the column width
#    clipping could cut it; also add width safety for fixed cols (44px)
#    and let the batter column stretch.
open(p, 'w').write(s)
print('table offset fix applied')
