"""EightFlow chart conversion window. All Tk operations stay on the UI thread."""
import os
from pathlib import Path
import queue
import threading
import tkinter as tk
from tkinter import ttk, filedialog, messagebox
from convert import convert, destination, LIMITS

INK, MUTED, ACCENT = "#15283c", "#536a80", "#006c69"
BG, WHITE = "#edf2f6", "#ffffff"
FONT = "Microsoft YaHei UI" if os.name == "nt" else "Noto Sans CJK SC"


def run_batch(files, parent, angle, ms, limits, events):
    for path in files:
        try:
            result = convert(path, parent, angle, ms, limits)
            events.put((path, result, None))
        except Exception as exc:
            events.put((path, None, str(exc) or type(exc).__name__))
    events.put(None)


class Window:
    def __init__(self, root, files=(), output=None, angle=30, ms=100, limits=LIMITS):
        self.root, self.limits = root, limits
        self.files = list(dict.fromkeys(Path(p).resolve() for p in files))
        self.busy = False
        self.folder = tk.StringVar(value=str(output.resolve()) if output else "")
        self.angle = tk.StringVar(value=f"{angle:g}")
        self.ms = tk.StringVar(value=f"{ms:g}")
        root.title("EightFlow   ·   谱面转换")
        root.configure(bg=BG)
        root.option_add("*Font", (FONT, 10))
        root.protocol("WM_DELETE_WINDOW", self.close)
        header = tk.Frame(root, bg=INK, padx=24, pady=14)
        header.pack(fill="x")
        tk.Label(header,text="EIGHT FLOW",font=("Segoe UI",16,"bold"),bg=INK,fg="#74eddb").pack(side="left")
        tk.Label(header,text="ADOFAI   →   八轨下落谱",bg=INK,fg=WHITE).pack(side="right")

        body = tk.Frame(root, bg=WHITE, padx=20, pady=16)
        body.pack(fill="both",expand=True,padx=20,pady=(16,8))
        body.columnconfigure(0,weight=1)
        body.rowconfigure(1,weight=1)
        def title(text,row):
            tk.Label(body,text=text,bg=WHITE,fg=INK,font=(FONT,10,"bold")).grid(row=row,column=0,sticky="w")
        title("谱面文件",0)
        buttons=tk.Frame(body,bg=WHITE)
        buttons.grid(row=0,column=1,sticky="e")
        self.clear_btn=ttk.Button(buttons,text="清空",width=7,command=self.clear)
        self.clear_btn.pack(side="left",padx=8)
        self.add_btn=ttk.Button(buttons,text="添加谱面…",command=self.pick)
        self.add_btn.pack(side="left")
        table=tk.Frame(body,bg=WHITE)
        table.grid(row=1,column=0,columnspan=2,sticky="nsew",pady=(8,14))
        self.listbox=tk.Listbox(table,height=4,width=56,relief="flat",bg="#f3f7fa",fg=INK,
                                selectbackground=ACCENT,activestyle="none",borderwidth=4)
        for axis,side,fill in [("horizontal","bottom","x"),("vertical","right","y")]:
            direction=fill+"view"
            scroll=ttk.Scrollbar(table, orient=axis,command=getattr(self.listbox,direction))
            scroll.pack(side=side,fill=fill)
            self.listbox.configure(**{fill+"scrollcommand":scroll.set})
        self.listbox.pack(fill="both",expand=True)
        title("输出目录",2)
        self.browse=ttk.Button(body,text="选择目录…",command=self.pick_output)
        self.browse.grid(row=2,column=1,sticky="e")
        self.entry=ttk.Entry(body,textvariable=self.folder)
        self.entry.grid(row=3,column=0,columnspan=2,sticky="ew",pady=(8,4))
        self.preview=tk.Label(body,anchor="w",justify="left",fg=MUTED,bg=WHITE,wraplength=520)
        self.preview.grid(row=4,column=0,columnspan=2,sticky="ew")
        options=tk.Frame(body,bg=WHITE)
        options.grid(row=5,column=0,columnspan=2,pady=(16,0),sticky="w")
        self.fields=[self.entry]
        for label,var,unit in [("多押角度上限",self.angle,"°"),("相邻时间上限",self.ms,"ms")]:
            tk.Label(options,text=label,bg=WHITE,fg=INK).pack(side="left")
            field=ttk.Entry(options,textvariable=var,width=6,justify="center")
            field.pack(side="left",padx=6)
            self.fields.append(field)
            tk.Label(options,text=unit,bg=WHITE,fg=MUTED).pack(side="left",padx=(0,16))
        foot=tk.Frame(root,bg=BG)
        foot.pack(fill="x",padx=20,pady=(6,18))
        self.start_btn=tk.Button(foot,text="开始转换",bg=ACCENT,fg=WHITE,activebackground="#005451",
                                 activeforeground=WHITE,relief="flat",padx=18,pady=6,command=self.start)
        self.start_btn.pack(side="right")
        self.open_btn=ttk.Button(foot,text="打开结果",state="disabled",command=self.open_result)
        self.open_btn.pack(side="right",padx=10)
        self.status=tk.Label(foot,fg=MUTED,bg=BG,anchor="w")
        self.status.pack(side="left")
        self.controls=[self.add_btn,self.clear_btn,self.browse,*self.fields]
        self.folder.trace_add("write",self.refresh)
        self.refresh()
        root.update_idletasks()
        root.minsize(max(620,root.winfo_reqwidth()),root.winfo_reqheight())

    def pick(self):
        paths=filedialog.askopenfilenames(parent=self.root,title="选择一个或多个谱面",filetypes=[("ADOFAI","*.adofai")])
        self.files=list(dict.fromkeys(self.files+[Path(p) for p in paths]))
        self.refresh()

    def clear(self):
        self.files.clear()
        self.refresh()

    def pick_output(self):
        path=filedialog.askdirectory(parent=self.root,title="选择输出父目录",mustexist=False)
        if path:
            self.folder.set(path)
            self.entry.xview_moveto(1)

    def refresh(self,*_):
        self.open_btn.configure(state="disabled")
        self.listbox.delete(0,"end")
        parent=self.folder.get().strip().strip('"')
        reserved=set()
        for path in self.files:
            label=path.name if len(self.files)==1 else f"{path.parent.name}\\{path.name}"
            if parent:
                try:
                    target=destination(Path(parent).expanduser(),path,reserved)
                    reserved.add(target)
                    label+=f"   →   {target.name}"
                except (OSError,ValueError,RuntimeError):
                    label+="   ·   路径无效"
            self.listbox.insert("end",label)
        if not self.files:
            self.listbox.insert("end","添加一个或多个 .adofai 文件")
        hint="请指定保存位置，每份谱面将生成独立文件夹。"
        if reserved:
            hint="将生成  "+str(next(iter(reserved))) if len(reserved)==1 else f"将创建 {len(reserved)} 个子目录，文件夹名见上方列表。"
        self.preview.configure(text=hint)
        self.status.configure(text=f"已选择 {len(self.files)} 份谱面" if self.files else "等待添加谱面")
        self.start_btn.configure(state="normal" if self.files and parent else "disabled")

    def start(self):
        if self.busy or not self.files:
            return
        try:
            angle,ms=float(self.angle.get()),float(self.ms.get())
            if not (0<=angle<=360 and 0<=ms<=10000):
                raise ValueError
        except ValueError:
            messagebox.showerror("参数无效","角度请输入 0 到 360，时间请输入 0 到 10000 毫秒。")
            return
        value=self.folder.get().strip().strip('"')
        if not value:
            return
        try:
            parent=Path(value).expanduser()
            if not parent.is_absolute() or (parent.exists() and not parent.is_dir()):
                raise ValueError("请选择文件夹或输入完整目录路径。")
        except (ValueError,RuntimeError,OSError) as exc:
            messagebox.showerror("输出目录无效",str(exc))
            return
        self.refresh()
        self.busy=True
        self.results,self.errors=[],[]
        self.parent=parent
        self.events=queue.Queue()
        for item in self.controls+[self.start_btn]:
            item.configure(state="disabled")
        self.status.configure(text=f"正在转换  1 / {len(self.files)}")
        threading.Thread(target=run_batch,args=(self.files.copy(),parent,angle,ms,self.limits,self.events)).start()
        self.root.after(60,self.poll)

    def poll(self):
        while True:
            try:
                event=self.events.get_nowait()
            except queue.Empty:
                self.root.after(60,self.poll)
                return
            if event is None:
                break
            file,result,error=event
            self.listbox.delete(0)
            if error:
                self.errors.append(f"{file.name}：{error}")
                self.listbox.insert("end",f"失败   {file.name}   {error}")
            else:
                self.results.append(result)
                self.listbox.insert("end",f"完成   {file.name}   →   {result.name}")
            done=len(self.errors)+len(self.results)
            self.status.configure(text=f"已处理 {done} / {len(self.files)}")
        self.busy=False
        for item in self.controls+[self.start_btn]:
            item.configure(state="normal")
        self.status.configure(text=f"成功 {len(self.results)} 份   ·   失败 {len(self.errors)} 份")
        if self.results:
            self.target=self.results[0] if len(self.results)==1 else self.parent
            self.preview.configure(text="已保存到  "+str(self.target))
            self.open_btn.configure(state="normal")
        else:
            self.preview.configure(text="转换失败，请查看上方提示。")
        if self.errors:
            messagebox.showwarning("部分谱面未生成","\n".join(self.errors[:5]))

    def open_result(self):
        try:
            os.startfile(str(self.target))
        except OSError as exc:
            messagebox.showerror("无法打开目录",str(exc))

    def close(self):
        if self.busy:
            messagebox.showinfo("转换中","请等待本次转换完成后再关闭窗口。")
        else:
            self.root.destroy()


def launch(*args):
    root=tk.Tk()
    Window(root,*args)
    root.mainloop()
    return 0
