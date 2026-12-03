#include "imgui/imgui.h"
#include "imgui/imgui_impl_glfw.h"
#include "imgui/imgui_impl_opengl3.h"
#include <GLFW/glfw3.h>

#include "class.hpp"
#include "behave.hpp"
#include "db.hpp"
#include "user.hpp"

#include <cstdio>
#include <cstring>
#include <sstream>
#include <string>
#include <vector>

using namespace std;

const string DB_FILE = "instructions.db";
const string STORAGE_FILE = "custom_instructions.txt";
const char *CATEGORY_NAMES[5] = {"Data Transfer", "Arithmetic", "Logical", "Branch", "Control"};

void save_all_storage(ins_list lists[5])
{
    sync_to_sqlite(DB_FILE, lists);
    save_instructions_to_file(STORAGE_FILE, lists);
}

// Apply an Intel 8085 Silicon & Copper-Gold Accent Theme to Dear ImGui
void apply_8085_theme()
{
    ImGui::StyleColorsDark();
    ImGuiStyle &style = ImGui::GetStyle();
    style.WindowRounding = 6.0f;
    style.FrameRounding = 4.0f;
    style.GrabRounding = 4.0f;
    style.TabRounding = 4.0f;
    style.FramePadding = ImVec2(8, 5);
    style.ItemSpacing = ImVec2(10, 8);

    ImVec4 *colors = style.Colors;
    colors[ImGuiCol_WindowBg] = ImVec4(0.07f, 0.09f, 0.15f, 1.00f); // #111827 Silicon Dark
    colors[ImGuiCol_ChildBg] = ImVec4(0.11f, 0.15f, 0.22f, 1.00f);  // #1E293B Slate
    colors[ImGuiCol_FrameBg] = ImVec4(0.15f, 0.20f, 0.29f, 1.00f);
    colors[ImGuiCol_FrameBgHovered] = ImVec4(0.22f, 0.29f, 0.41f, 1.00f);
    colors[ImGuiCol_TitleBgActive] = ImVec4(0.85f, 0.47f, 0.02f, 1.00f); // Copper Gold
    colors[ImGuiCol_Button] = ImVec4(0.15f, 0.39f, 0.92f, 1.00f);        // Cobalt Trace
    colors[ImGuiCol_ButtonHovered] = ImVec4(0.23f, 0.51f, 0.96f, 1.00f);
    colors[ImGuiCol_ButtonActive] = ImVec4(0.85f, 0.47f, 0.02f, 1.00f);
    colors[ImGuiCol_Tab] = ImVec4(0.12f, 0.16f, 0.24f, 1.00f);
    colors[ImGuiCol_TabHovered] = ImVec4(0.85f, 0.47f, 0.02f, 0.85f);
    colors[ImGuiCol_TabSelected] = ImVec4(0.85f, 0.47f, 0.02f, 1.00f); // Copper Gold
    colors[ImGuiCol_Header] = ImVec4(0.85f, 0.47f, 0.02f, 0.45f);
    colors[ImGuiCol_HeaderHovered] = ImVec4(0.85f, 0.47f, 0.02f, 0.70f);
}

int main()
{
    // 1. Initialize Data Layer (SQLite3 + File I/O + Doubly Linked List)
    ins_list lists[5];
    init_database(DB_FILE);
    init_user_tables(DB_FILE);

    int loaded_rows = load_from_sqlite(DB_FILE, lists);
    if (loaded_rows <= 0)
    {
        if (load_from_reference_txt("instruction.txt", lists))
        {
            lists[2].add_tail("ANA", "Logical AND register with Accumulator.", "ANA B");
            lists[2].add_tail("ORA", "Logical OR register with Accumulator.", "ORA B");
            lists[3].add_tail("JMP", "Unconditional jump to 16-bit memory address.", "JMP 2000H");
            lists[4].add_tail("HLT", "Stops processor execution.", "HLT");
        }
        else
        {
            lists[0].add_tail("MOV", "Copies one register into another.", "MOV B, A");
            lists[1].add_tail("ADD", "Adds a register to A.", "ADD B");
            lists[4].add_tail("HLT", "Stops the processor.", "HLT");
        }
        save_all_storage(lists);
    }

    // 2. Initialize GLFW + OpenGL3 Window
    if (!glfwInit())
        return 1;
    const char *glsl_version = "#version 130";
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);

    GLFWwindow *window = glfwCreateWindow(1220, 760, "8085 Instruction Learning Simulator (C++ / Dear ImGui / SQLite3)", nullptr, nullptr);
    if (!window)
    {
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1); // VSync

    // 3. Initialize Dear ImGui Context
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.FontGlobalScale = 1.15f;
    apply_8085_theme();

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init(glsl_version);

    // Application UI State
    bool logged_in = false;
    Student current_student;
    char auth_user[64] = "";
    char auth_pass[64] = "";
    string auth_msg = "";

    // Library & CRUD State
    int selected_cat = 0; // 0..4 categories, 5 = All
    char search_buf[64] = "";
    int new_cat = 0;
    char new_mnem[32] = "", new_syn[64] = "", new_bytes[16] = "1";
    char new_desc[256] = "", new_act[128] = "", new_flg[64] = "None", new_ex[64] = "";

    char edit_target[64] = "", edit_desc[256] = "", edit_flg[64] = "", edit_ex[64] = "";
    string crud_status = "";

    // Simulator State
    Simulator sim;
    char code_buf[1024] = "MVI A, 25H\nMVI B, 14H\nADD B\n";
    string sim_log = "Ready. Click 'Load into Queue' to begin.";

    // Quiz State
    int quiz_answers[5] = {-1, -1, -1, -1, -1};
    bool quiz_submitted = false;
    int quiz_score = 0;

    // 4. Main GUI Render Loop
    while (!glfwWindowShouldClose(window))
    {
        glfwPollEvents();
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        // Full-viewport host window
        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(io.DisplaySize);
        ImGui::Begin("MainHost", nullptr,
                     ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                         ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse);

        // --- LOGIN / SIGN UP PORTAL ---
        if (!logged_in)
        {
            ImGui::SetCursorPos(ImVec2(io.DisplaySize.x * 0.5f - 220, io.DisplaySize.y * 0.5f - 170));
            ImGui::BeginChild("AuthCard", ImVec2(440, 320), true);
            ImGui::TextColored(ImVec4(0.96f, 0.62f, 0.04f, 1.0f), "INTEL 8085A LEARNING SIMULATOR");
            ImGui::TextDisabled("Student Account Portal (SQLite3 + Timestamps + Streaks)");
            ImGui::Separator();
            ImGui::Spacing();

            ImGui::InputText("Username", auth_user, sizeof(auth_user));
            ImGui::InputText("Password", auth_pass, sizeof(auth_pass), ImGuiInputTextFlags_Password);
            ImGui::Spacing();

            if (ImGui::Button("Log In", ImVec2(195, 36)))
            {
                if (login_student(DB_FILE, trim(auth_user), trim(auth_pass), current_student))
                {
                    logged_in = true;
                    auth_msg.clear();
                }
                else
                {
                    auth_msg = "Invalid username or password.";
                }
            }
            ImGui::SameLine();
            if (ImGui::Button("Sign Up", ImVec2(195, 36)))
            {
                if (signup_student(DB_FILE, trim(auth_user), trim(auth_pass), current_student))
                {
                    logged_in = true;
                    auth_msg.clear();
                }
                else
                {
                    auth_msg = "Username already taken or empty.";
                }
            }

            if (!auth_msg.empty())
            {
                ImGui::Spacing();
                ImGui::TextColored(ImVec4(0.95f, 0.35f, 0.35f, 1.0f), "%s", auth_msg.c_str());
            }
            ImGui::EndChild();
        }
        // --- MAIN SIMULATOR WORKSPACE ---
        else
        {
            // Top Status Bar
            ImGui::TextColored(ImVec4(0.96f, 0.62f, 0.04f, 1.0f), "8085 INSTRUCTION LEARNING SIMULATOR");
            ImGui::SameLine(ImGui::GetWindowWidth() - 480);
            ImGui::Text("Student: %s  |  Streak: %d day(s)",
                        current_student.get_username().c_str(), current_student.get_streak());
            ImGui::SameLine();
            if (ImGui::SmallButton("Log Out"))
            {
                log_milestone(DB_FILE, current_student.get_id(), "LOGOUT", "Logged out from GUI");
                logged_in = false;
                memset(auth_pass, 0, sizeof(auth_pass));
            }
            ImGui::Separator();

            if (ImGui::BeginTabBar("MainTabs"))
            {
                // =========================================================
                // TAB 1: INSTRUCTION LIBRARY (DLL + SEARCH + CRUD)
                // =========================================================
                if (ImGui::BeginTabItem("Instruction Library (DLL & CRUD)"))
                {
                    ImGui::BeginChild("LeftList", ImVec2(760, 0), true);
                    ImGui::SetNextItemWidth(260);
                    ImGui::InputTextWithHint("##search", "Search mnemonic (e.g., MOV, ADD)...", search_buf, sizeof(search_buf));
                    ImGui::SameLine();
                    const char *filter_opts[6] = {"Data Transfer", "Arithmetic", "Logical", "Branch", "Control", "All Categories"};
                    ImGui::SetNextItemWidth(180);
                    ImGui::Combo("Category", &selected_cat, filter_opts, 6);

                    ImGui::Spacing();
                    if (ImGui::BeginTable("InsTable", 5, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY))
                    {
                        ImGui::TableSetupColumn("Syntax", ImGuiTableColumnFlags_WidthFixed, 120);
                        ImGui::TableSetupColumn("Bytes", ImGuiTableColumnFlags_WidthFixed, 50);
                        ImGui::TableSetupColumn("Flags", ImGuiTableColumnFlags_WidthFixed, 110);
                        ImGui::TableSetupColumn("Meaning", ImGuiTableColumnFlags_WidthStretch);
                        ImGui::TableSetupColumn("Action", ImGuiTableColumnFlags_WidthFixed, 75);
                        ImGui::TableHeadersRow();

                        string q = to_upper(trim(search_buf));
                        int start_c = (selected_cat == 5) ? 0 : selected_cat;
                        int end_c = (selected_cat == 5) ? 4 : selected_cat;

                        for (int c = start_c; c <= end_c; c++)
                        {
                            ins *curr = lists[c].get_head();
                            while (curr != nullptr)
                            {
                                ins *next_ptr = curr->get_next(); // Save before potential delete
                                string m_up = to_upper(curr->get_mnemonic());
                                string s_up = to_upper(curr->get_syntax());

                                if (q.empty() || m_up.find(q) != string::npos || s_up.find(q) != string::npos)
                                {
                                    ImGui::TableNextRow();
                                    ImGui::TableSetColumnIndex(0);
                                    ImGui::TextColored(ImVec4(0.96f, 0.62f, 0.04f, 1.0f), "%s", curr->get_syntax().c_str());

                                    ImGui::TableSetColumnIndex(1);
                                    ImGui::Text("%s", curr->get_bytes().c_str());

                                    ImGui::TableSetColumnIndex(2);
                                    ImGui::Text("%s", curr->get_flags().c_str());

                                    ImGui::TableSetColumnIndex(3);
                                    ImGui::TextWrapped("%s (Ex: %s)", curr->get_description().c_str(), curr->get_example().c_str());

                                    ImGui::TableSetColumnIndex(4);
                                    ImGui::PushID(curr);
                                    if (ImGui::SmallButton("Delete"))
                                    {
                                        string del_syn = curr->get_syntax();
                                        lists[c].delete_ins(del_syn);
                                        save_all_storage(lists);
                                        log_milestone(DB_FILE, current_student.get_id(), "CRUD_DELETE", "Deleted: " + del_syn);
                                        crud_status = "Deleted " + del_syn;
                                    }
                                    ImGui::PopID();
                                }
                                curr = next_ptr;
                            }
                        }
                        ImGui::EndTable();
                    }
                    ImGui::EndChild();

                    ImGui::SameLine();

                    // Right Panel: Create & Update Forms
                    ImGui::BeginChild("RightCRUD", ImVec2(0, 0), true);
                    ImGui::TextColored(ImVec4(0.96f, 0.62f, 0.04f, 1.0f), "CREATE NEW INSTRUCTION");
                    ImGui::Combo("Target List", &new_cat, CATEGORY_NAMES, 5);
                    ImGui::InputText("Mnemonic", new_mnem, sizeof(new_mnem));
                    ImGui::InputText("Syntax", new_syn, sizeof(new_syn));
                    ImGui::InputText("Bytes", new_bytes, sizeof(new_bytes));
                    ImGui::InputText("Meaning", new_desc, sizeof(new_desc));
                    ImGui::InputText("Action", new_act, sizeof(new_act));
                    ImGui::InputText("Flags", new_flg, sizeof(new_flg));
                    ImGui::InputText("Example", new_ex, sizeof(new_ex));

                    if (ImGui::Button("Add & Save to SQLite3", ImVec2(-1, 32)))
                    {
                        if (strlen(new_mnem) > 0 && strlen(new_syn) > 0)
                        {
                            lists[new_cat].add_tail(new ins(new_mnem, new_syn, new_bytes, new_desc, new_act, new_flg, new_ex));
                            save_all_storage(lists);
                            log_milestone(DB_FILE, current_student.get_id(), "CRUD_CREATE", string("Added: ") + new_syn);
                            crud_status = string("Added ") + new_syn;
                            memset(new_mnem, 0, sizeof(new_mnem));
                            memset(new_syn, 0, sizeof(new_syn));
                            memset(new_desc, 0, sizeof(new_desc));
                        }
                    }

                    ImGui::Spacing();
                    ImGui::Separator();
                    ImGui::Spacing();
                    ImGui::TextColored(ImVec4(0.96f, 0.62f, 0.04f, 1.0f), "UPDATE EXISTING INSTRUCTION");
                    ImGui::InputText("Target Syntax", edit_target, sizeof(edit_target));
                    ImGui::InputText("New Meaning", edit_desc, sizeof(edit_desc));
                    ImGui::InputText("New Flags", edit_flg, sizeof(edit_flg));
                    ImGui::InputText("New Example", edit_ex, sizeof(edit_ex));

                    if (ImGui::Button("Update Record", ImVec2(-1, 32)))
                    {
                        bool ok = false;
                        for (int i = 0; i < 5; i++)
                        {
                            if (lists[i].update_ins(edit_target, edit_desc, edit_flg, edit_ex))
                            {
                                ok = true;
                                break;
                            }
                        }
                        if (ok)
                        {
                            save_all_storage(lists);
                            log_milestone(DB_FILE, current_student.get_id(), "CRUD_UPDATE", string("Updated: ") + edit_target);
                            crud_status = string("Updated ") + edit_target;
                        }
                        else
                        {
                            crud_status = "Instruction not found.";
                        }
                    }

                    if (!crud_status.empty())
                    {
                        ImGui::Spacing();
                        ImGui::TextColored(ImVec4(0.30f, 0.85f, 0.55f, 1.0f), "%s", crud_status.c_str());
                    }
                    ImGui::EndChild();
                    ImGui::EndTabItem();
                }

                // =========================================================
                // TAB 2: EXECUTION SIMULATOR (QUEUE + STACK UNDO)
                // =========================================================
                if (ImGui::BeginTabItem("Execution Simulator (Queue & Stack)"))
                {
                    ImGui::BeginChild("SimEditor", ImVec2(420, 0), true);
                    ImGui::TextColored(ImVec4(0.96f, 0.62f, 0.04f, 1.0f), "8085 ASSEMBLY PROGRAM");
                    ImGui::TextDisabled("Supported: MVI, MOV, ADD, ADI, SUB, INR, DCR, HLT");
                    ImGui::InputTextMultiline("##code", code_buf, sizeof(code_buf), ImVec2(-1, 240));

                    if (ImGui::Button("Load into Queue", ImVec2(-1, 34)))
                    {
                        sim.reset();
                        stringstream ss(code_buf);
                        string line;
                        int count = 0;
                        while (getline(ss, line))
                        {
                            if (!trim(line).empty())
                            {
                                sim.add_instruction(line);
                                count++;
                            }
                        }
                        sim_log = "Loaded " + to_string(count) + " instruction(s) into FIFO Queue.";
                        if (count > 0)
                        {
                            log_milestone(DB_FILE, current_student.get_id(), "SIMULATOR",
                                          "Loaded " + to_string(count) + " instructions in GUI");
                        }
                    }

                    if (ImGui::Button("Step Next (Queue Pop)", ImVec2(195, 36)))
                    {
                        sim.step_next();
                        sim_log = "Executed: " + sim.get_cpu().last_cmd;
                    }
                    ImGui::SameLine();
                    if (ImGui::Button("Undo Step (Stack Pop)", ImVec2(195, 36)))
                    {
                        sim.undo();
                        sim_log = "Restored state prior to step.";
                    }

                    ImGui::Spacing();
                    ImGui::TextWrapped("Status: %s", sim_log.c_str());
                    ImGui::EndChild();

                    ImGui::SameLine();

                    // Right Inspector: Live Registers, Flags, Queue & Stack
                    ImGui::BeginChild("SimInspector", ImVec2(0, 0), true);
                    const CPU &cpu = sim.get_cpu();

                    ImGui::TextColored(ImVec4(0.96f, 0.62f, 0.04f, 1.0f), "8085 CPU REGISTERS (HEX)");
                    if (ImGui::BeginTable("RegTable", 7, ImGuiTableFlags_Borders))
                    {
                        const char *r_names[7] = {"A (Acc)", "B", "C", "D", "E", "H", "L"};
                        int r_vals[7] = {cpu.A, cpu.B, cpu.C, cpu.D, cpu.E, cpu.H, cpu.L};
                        for (int i = 0; i < 7; i++)
                            ImGui::TableSetupColumn(r_names[i]);
                        ImGui::TableHeadersRow();
                        ImGui::TableNextRow();
                        for (int i = 0; i < 7; i++)
                        {
                            ImGui::TableSetColumnIndex(i);
                            ImGui::Text("%02XH", r_vals[i]);
                        }
                        ImGui::EndTable();
                    }

                    ImGui::Spacing();
                    ImGui::TextColored(ImVec4(0.96f, 0.62f, 0.04f, 1.0f), "CPU STATUS FLAGS");
                    if (ImGui::BeginTable("FlagTable", 5, ImGuiTableFlags_Borders))
                    {
                        const char *f_names[5] = {"Sign (S)", "Zero (Z)", "Aux Carry (AC)", "Parity (P)", "Carry (CY)"};
                        int f_vals[5] = {cpu.S, cpu.Z, cpu.AC, cpu.P, cpu.CY};
                        for (int i = 0; i < 5; i++)
                            ImGui::TableSetupColumn(f_names[i]);
                        ImGui::TableHeadersRow();
                        ImGui::TableNextRow();
                        for (int i = 0; i < 5; i++)
                        {
                            ImGui::TableSetColumnIndex(i);
                            ImGui::TextColored(f_vals[i] ? ImVec4(0.30f, 0.85f, 0.55f, 1.0f) : ImVec4(0.6f, 0.6f, 0.6f, 1.0f),
                                               "%d", f_vals[i]);
                        }
                        ImGui::EndTable();
                    }

                    ImGui::Spacing();
                    ImGui::Separator();
                    ImGui::Spacing();

                    // Visualize Queue (FIFO) & Stack (LIFO) Side by Side
                    ImGui::BeginChild("QueueView", ImVec2(360, 0), true);
                    ImGui::TextColored(ImVec4(0.38f, 0.65f, 0.98f, 1.0f), "EXECUTION QUEUE (FIFO: %d)", sim.get_queue_size());
                    queue<string> q_copy = sim.get_queue_copy();
                    int q_idx = 1;
                    while (!q_copy.empty())
                    {
                        ImGui::BulletText("%d. %s", q_idx++, q_copy.front().c_str());
                        q_copy.pop();
                    }
                    ImGui::EndChild();

                    ImGui::SameLine();

                    ImGui::BeginChild("StackView", ImVec2(0, 0), true);
                    ImGui::TextColored(ImVec4(0.96f, 0.62f, 0.04f, 1.0f), "UNDO HISTORY STACK (LIFO: %d)", sim.get_history_size());
                    stack<CPU> s_copy = sim.get_history_copy();
                    while (!s_copy.empty())
                    {
                        CPU snap = s_copy.top();
                        ImGui::BulletText("Before [%s] -> A=%02XH, B=%02XH", snap.last_cmd.c_str(), snap.A, snap.B);
                        s_copy.pop();
                    }
                    ImGui::EndChild();

                    ImGui::EndChild();
                    ImGui::EndTabItem();
                }

                // =========================================================
                // TAB 3: INTERACTIVE KNOWLEDGE QUIZ
                // =========================================================
                if (ImGui::BeginTabItem("Knowledge Quiz"))
                {
                    ImGui::BeginChild("QuizPane", ImVec2(0, 0), true);
                    const char *questions[5] = {
                        "1. Which flags are affected by data transfer instructions like MOV and MVI?",
                        "2. If Register A = 05H and B = 0AH, what is A after 'ADD B'?",
                        "3. Which flag is NOT affected by the INR (Increment) instruction?",
                        "4. How many bytes does 'MVI A, 25H' occupy in memory?",
                        "5. What does 'XCHG' do in the 8085 microprocessor?"};
                    const char *opts[5][4] = {
                        {"All 5 flags", "Only Zero and Carry", "None", "Only Sign and Parity"},
                        {"0FH", "15H", "05H", "00H"},
                        {"Zero (Z)", "Sign (S)", "Parity (P)", "Carry (CY)"},
                        {"1 byte", "2 bytes", "3 bytes", "4 bytes"},
                        {"Clears Register A", "Swaps BC with DE", "Swaps HL with DE", "Halts the CPU"}};
                    int correct[5] = {2, 0, 3, 1, 2};

                    for (int i = 0; i < 5; i++)
                    {
                        ImGui::TextColored(ImVec4(0.96f, 0.62f, 0.04f, 1.0f), "%s", questions[i]);
                        for (int j = 0; j < 4; j++)
                        {
                            ImGui::PushID(i * 10 + j);
                            ImGui::RadioButton(opts[i][j], &quiz_answers[i], j);
                            ImGui::SameLine();
                            ImGui::PopID();
                        }
                        ImGui::NewLine();
                        ImGui::Spacing();
                    }

                    if (ImGui::Button("Submit Quiz & Save Score", ImVec2(240, 36)))
                    {
                        quiz_score = 0;
                        for (int i = 0; i < 5; i++)
                        {
                            if (quiz_answers[i] == correct[i])
                                quiz_score++;
                        }
                        quiz_submitted = true;
                        log_milestone(DB_FILE, current_student.get_id(), "QUIZ",
                                      "Completed GUI 8085 Quiz", to_string(quiz_score) + "/5");
                    }

                    if (quiz_submitted)
                    {
                        ImGui::SameLine();
                        ImGui::TextColored(ImVec4(0.30f, 0.85f, 0.55f, 1.0f),
                                           "Score: %d / 5 (Saved to SQLite3 Milestones!)", quiz_score);
                    }
                    ImGui::EndChild();
                    ImGui::EndTabItem();
                }

                // =========================================================
                // TAB 4: STUDENT MILESTONES & STREAK (SQLITE3)
                // =========================================================
                if (ImGui::BeginTabItem("Milestones & Streak"))
                {
                    ImGui::BeginChild("MilestonePane", ImVec2(0, 0), true);
                    ImGui::Text("Student: %s   |   Member Since: %s   |   Daily Streak: %d day(s)",
                                current_student.get_username().c_str(),
                                current_student.get_created_at().c_str(),
                                current_student.get_streak());
                    ImGui::Separator();
                    ImGui::Spacing();

                    vector<MilestoneRow> rows = fetch_student_milestones(DB_FILE, current_student.get_id());
                    if (ImGui::BeginTable("MilestoneTable", 4, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY))
                    {
                        ImGui::TableSetupColumn("Timestamp", ImGuiTableColumnFlags_WidthFixed, 175);
                        ImGui::TableSetupColumn("Activity Type", ImGuiTableColumnFlags_WidthFixed, 130);
                        ImGui::TableSetupColumn("Details", ImGuiTableColumnFlags_WidthStretch);
                        ImGui::TableSetupColumn("Score", ImGuiTableColumnFlags_WidthFixed, 80);
                        ImGui::TableHeadersRow();

                        for (const auto &r : rows)
                        {
                            ImGui::TableNextRow();
                            ImGui::TableSetColumnIndex(0);
                            ImGui::Text("%s", r.timestamp.c_str());
                            ImGui::TableSetColumnIndex(1);
                            ImGui::TextColored(ImVec4(0.96f, 0.62f, 0.04f, 1.0f), "%s", r.activity_type.c_str());
                            ImGui::TableSetColumnIndex(2);
                            ImGui::Text("%s", r.details.c_str());
                            ImGui::TableSetColumnIndex(3);
                            ImGui::Text("%s", r.score.c_str());
                        }
                        ImGui::EndTable();
                    }
                    ImGui::EndChild();
                    ImGui::EndTabItem();
                }

                ImGui::EndTabBar();
            }
        }

        ImGui::End();

        // Render Frame
        ImGui::Render();
        int display_w, display_h;
        glfwGetFramebufferSize(window, &display_w, &display_h);
        glViewport(0, 0, display_w, display_h);
        glClearColor(0.07f, 0.09f, 0.15f, 1.00f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(window);
    }

    // Cleanup
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}