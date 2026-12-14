using System;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Text;
using System.IO;
using System.Runtime.InteropServices;
using System.Threading.Tasks;
using System.Windows.Forms;

namespace PoliceRadioSetup {
    static class Program {
        [STAThread]
        static void Main(string[] args) {
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            using(var form=new SetupForm(Application.StartupPath)) {
                if(args.Length==2&&args[0]=="--preview") {form.SavePreview(args[1]);return;}
                Application.Run(form);
            }
        }
    }

    static class NativeWindowTheme {
        [DllImport("user32.dll")] public static extern bool ReleaseCapture();
        [DllImport("user32.dll")] public static extern IntPtr SendMessage(IntPtr hWnd,int msg,IntPtr wParam,IntPtr lParam);
        [DllImport("dwmapi.dll")] static extern int DwmSetWindowAttribute(IntPtr hwnd,int attr,ref int attrValue,int attrSize);
        [StructLayout(LayoutKind.Sequential)] struct MARGINS { public int Left,Right,Top,Bottom; }
        [DllImport("dwmapi.dll")] static extern int DwmExtendFrameIntoClientArea(IntPtr hwnd,ref MARGINS pMarInset);
        public const int WM_NCLBUTTONDOWN=0xA1;
        public const int HTCAPTION=0x2;
        public static void Apply(IntPtr handle) {
            try {
                int cornerPreference=2; // DWMWCP_ROUND on Windows 11
                DwmSetWindowAttribute(handle,33,ref cornerPreference,sizeof(int));
                int darkMode=1;
                DwmSetWindowAttribute(handle,20,ref darkMode,sizeof(int));
                var margins=new MARGINS{Left=1,Right=1,Top=1,Bottom=1};
                DwmExtendFrameIntoClientArea(handle,ref margins);
            } catch {}
        }
    }

    static class GdiExtensions {
        public static GraphicsPath RoundedRect(RectangleF bounds,float radius) {
            var path=new GraphicsPath();
            float d=Math.Max(1f,radius*2f);
            if(d>bounds.Width)d=bounds.Width;
            if(d>bounds.Height)d=bounds.Height;
            path.AddArc(bounds.X,bounds.Y,d,d,180,90);
            path.AddArc(bounds.Right-d,bounds.Y,d,d,270,90);
            path.AddArc(bounds.Right-d,bounds.Bottom-d,d,d,0,90);
            path.AddArc(bounds.X,bounds.Bottom-d,d,d,90,90);
            path.CloseFigure();
            return path;
        }
        public static void FillRounded(Graphics g,Brush brush,RectangleF bounds,float radius) {
            using(var path=RoundedRect(bounds,radius))g.FillPath(brush,path);
        }
        public static void DrawRounded(Graphics g,Pen pen,RectangleF bounds,float radius) {
            using(var path=RoundedRect(bounds,radius))g.DrawPath(pen,path);
        }
    }

    sealed class GlassCard:Panel {
        public Color FillColor=Color.FromArgb(158,21,15,43);
        public Color BorderColor=Color.FromArgb(72,255,134,196);
        public Color SpecularColor=Color.FromArgb(34,255,255,255);
        public float Radius=12f;
        public GlassCard() {
            SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.OptimizedDoubleBuffer,true);
            BackColor=Color.FromArgb(14,10,28);
        }
        protected override void OnPaintBackground(PaintEventArgs e) {
            var form=FindForm() as SetupForm;
            if(form!=null)form.PaintSurfaceBehind(e.Graphics,this);
            else using(var bg=new SolidBrush(BackColor))e.Graphics.FillRectangle(bg,ClientRectangle);

            e.Graphics.SmoothingMode=SmoothingMode.AntiAlias;
            var rect=new RectangleF(0.5f,0.5f,Width-1.5f,Height-1.5f);
            if(Radius>0f) {
                using(var fill=new SolidBrush(FillColor))GdiExtensions.FillRounded(e.Graphics,fill,rect,Radius);
                if(SpecularColor.A>0) {
                    using(var clip=GdiExtensions.RoundedRect(rect,Radius)) {
                        var state=e.Graphics.Save();
                        e.Graphics.SetClip(clip);
                        using(var spec=new LinearGradientBrush(new RectangleF(0,0,Width,Math.Min(26,Height)),SpecularColor,Color.FromArgb(0,255,255,255),90f)) {
                            e.Graphics.FillRectangle(spec,0,0,Width,Math.Min(26,Height));
                        }
                        e.Graphics.Restore(state);
                    }
                }
                using(var border=new Pen(BorderColor,1f))GdiExtensions.DrawRounded(e.Graphics,border,rect,Radius);
            } else {
                using(var fill=new SolidBrush(FillColor))e.Graphics.FillRectangle(fill,ClientRectangle);
                using(var border=new Pen(BorderColor,1f))e.Graphics.DrawLine(border,0,0,Width,0);
            }
        }
    }

    sealed class InputWell:Panel {
        public Color FillColor=Color.FromArgb(225,13,9,27);
        public Color BorderColor=Color.FromArgb(88,164,132,205);
        public InputWell() {
            SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.OptimizedDoubleBuffer,true);
            BackColor=Color.FromArgb(13,9,27);
        }
        protected override void OnPaintBackground(PaintEventArgs e) {
            var form=FindForm() as SetupForm;
            if(form!=null)form.PaintSurfaceBehind(e.Graphics,this);
            else using(var bg=new SolidBrush(BackColor))e.Graphics.FillRectangle(bg,ClientRectangle);

            e.Graphics.SmoothingMode=SmoothingMode.AntiAlias;
            var rect=new RectangleF(0.5f,0.5f,Width-1.5f,Height-1.5f);
            using(var fill=new SolidBrush(FillColor))GdiExtensions.FillRounded(e.Graphics,fill,rect,8f);
            using(var border=new Pen(BorderColor,1f))GdiExtensions.DrawRounded(e.Graphics,border,rect,8f);
        }
    }

    sealed class AccentStrip:Control {
        public Color BarColor=Color.FromArgb(131,233,217);
        public AccentStrip() {
            SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.OptimizedDoubleBuffer,true);
            BackColor=Color.FromArgb(14,10,28);
        }
        protected override void OnPaintBackground(PaintEventArgs e) {}
        protected override void OnPaint(PaintEventArgs e) {
            var form=FindForm() as SetupForm;
            if(form!=null)form.PaintSurfaceBehind(e.Graphics,this);
            else using(var bg=new SolidBrush(BackColor))e.Graphics.FillRectangle(bg,ClientRectangle);

            e.Graphics.SmoothingMode=SmoothingMode.AntiAlias;
            using(var glow=new SolidBrush(Color.FromArgb(70,BarColor)))GdiExtensions.FillRounded(e.Graphics,glow,new RectangleF(0,0,Width,Height),3f);
            using(var core=new SolidBrush(BarColor))GdiExtensions.FillRounded(e.Graphics,core,new RectangleF(1.5f,2f,Width-3f,Height-4f),2f);
        }
    }

    sealed class LauncherBadge:Control {
        public Color FillColor=Color.FromArgb(120,38,28,68);
        public Color BorderColor=Color.FromArgb(110,184,173,204);
        public Color InkColor=Color.FromArgb(228,220,245);
        public LauncherBadge() {
            SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.OptimizedDoubleBuffer,true);
            BackColor=Color.FromArgb(14,10,28);
            Font=new Font("Segoe UI Semibold",8.2f);
        }
        protected override void OnPaintBackground(PaintEventArgs e) {}
        protected override void OnPaint(PaintEventArgs e) {
            var form=FindForm() as SetupForm;
            if(form!=null)form.PaintSurfaceBehind(e.Graphics,this);
            else using(var bg=new SolidBrush(BackColor))e.Graphics.FillRectangle(bg,ClientRectangle);

            e.Graphics.SmoothingMode=SmoothingMode.AntiAlias;
            e.Graphics.TextRenderingHint=TextRenderingHint.ClearTypeGridFit;
            var rect=new RectangleF(0.5f,0.5f,Width-1.5f,Height-1.5f);
            using(var fill=new SolidBrush(FillColor))GdiExtensions.FillRounded(e.Graphics,fill,rect,Height/2f-1f);
            using(var border=new Pen(BorderColor,1f))GdiExtensions.DrawRounded(e.Graphics,border,rect,Height/2f-1f);
            TextRenderer.DrawText(e.Graphics,Text,Font,ClientRectangle,InkColor,TextFormatFlags.HorizontalCenter|TextFormatFlags.VerticalCenter|TextFormatFlags.SingleLine|TextFormatFlags.NoPrefix);
        }
    }

    sealed class NeonProgressBar:Control {
        int val;
        bool marquee;
        float marqueePos=-0.3f;
        readonly Timer anim=new Timer();
        public int Value {
            get { return val; }
            set { if(val==value)return; val=Math.Max(0,Math.Min(100,value));Invalidate(); }
        }
        public bool Marquee {
            get { return marquee; }
            set {
                if(marquee==value)return;
                marquee=value;
                if(marquee) { marqueePos=-0.3f; anim.Start(); }
                else anim.Stop();
                Invalidate();
            }
        }
        public NeonProgressBar() {
            SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.OptimizedDoubleBuffer,true);
            BackColor=Color.FromArgb(14,10,28);
            anim.Interval=25;
            anim.Tick+=delegate {
                marqueePos+=0.025f;
                if(marqueePos>1.1f)marqueePos=-0.3f;
                Invalidate();
            };
        }
        protected override void OnPaintBackground(PaintEventArgs e) {}
        protected override void OnPaint(PaintEventArgs e) {
            var form=FindForm() as SetupForm;
            if(form!=null)form.PaintSurfaceBehind(e.Graphics,this);
            else using(var bg=new SolidBrush(BackColor))e.Graphics.FillRectangle(bg,ClientRectangle);

            e.Graphics.SmoothingMode=SmoothingMode.AntiAlias;
            var track=new RectangleF(0.5f,0.5f,Width-1.5f,Height-1.5f);
            using(var bg=new SolidBrush(Color.FromArgb(115,12,8,26)))GdiExtensions.FillRounded(e.Graphics,bg,track,Height/2f);
            using(var border=new Pen(Color.FromArgb(60,255,255,255),1f))GdiExtensions.DrawRounded(e.Graphics,border,track,Height/2f);
            if(marquee) {
                float segW=Width*0.32f;
                float segX=marqueePos*Width;
                using(var clip=GdiExtensions.RoundedRect(track,Height/2f)) {
                    var state=e.Graphics.Save();
                    e.Graphics.SetClip(clip);
                    var seg=new RectangleF(segX,1f,segW,Height-2f);
                    using(var grad=new LinearGradientBrush(seg,Color.FromArgb(255,78,155),Color.FromArgb(60,232,217),0f)) {
                        GdiExtensions.FillRounded(e.Graphics,grad,seg,(Height-2f)/2f);
                    }
                    e.Graphics.Restore(state);
                }
            } else if(val>0) {
                float fillW=Math.Max(Height,(Width-2f)*(val/100f));
                var fillRect=new RectangleF(1f,1f,fillW,Height-2f);
                using(var grad=new LinearGradientBrush(new RectangleF(0,0,Width,Height),Color.FromArgb(255,78,155),Color.FromArgb(60,232,217),0f)) {
                    var blend=new ColorBlend(3);
                    blend.Colors=new[]{Color.FromArgb(255,78,155),Color.FromArgb(255,154,98),Color.FromArgb(60,232,217)};
                    blend.Positions=new[]{0f,0.55f,1f};
                    grad.InterpolationColors=blend;
                    GdiExtensions.FillRounded(e.Graphics,grad,fillRect,(Height-2f)/2f);
                }
            }
        }
        protected override void Dispose(bool disposing) {
            if(disposing)anim.Dispose();
            base.Dispose(disposing);
        }
    }

    enum ViceButtonVariant { Primary, Secondary, Warning, Cyan }

    sealed class ViceButton:Button {
        bool hover,pressed;
        public ViceButtonVariant Variant=ViceButtonVariant.Secondary;
        public ViceButton() {
            SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.OptimizedDoubleBuffer,true);
            BackColor=Color.FromArgb(14,10,28);
            FlatStyle=FlatStyle.Flat;
            Cursor=Cursors.Hand;
        }
        protected override void OnPaintBackground(PaintEventArgs e) {}
        protected override void OnMouseEnter(EventArgs e){hover=true;Invalidate();base.OnMouseEnter(e);}
        protected override void OnMouseLeave(EventArgs e){hover=pressed=false;Invalidate();base.OnMouseLeave(e);}
        protected override void OnMouseDown(MouseEventArgs e){pressed=true;Invalidate();base.OnMouseDown(e);}
        protected override void OnMouseUp(MouseEventArgs e){pressed=false;Invalidate();base.OnMouseUp(e);}
        protected override void OnPaint(PaintEventArgs e) {
            var form=FindForm() as SetupForm;
            if(form!=null)form.PaintSurfaceBehind(e.Graphics,this);
            else using(var bg=new SolidBrush(BackColor))e.Graphics.FillRectangle(bg,ClientRectangle);

            e.Graphics.SmoothingMode=SmoothingMode.AntiAlias;
            e.Graphics.TextRenderingHint=TextRenderingHint.ClearTypeGridFit;
            var rect=new RectangleF(1f,1f,Width-2.5f,Height-2.5f);
            Color ink;
            Color borderColor;
            if(!Enabled) {
                using(var bg=new SolidBrush(Color.FromArgb(115,24,18,40)))GdiExtensions.FillRounded(e.Graphics,bg,rect,9f);
                borderColor=Color.FromArgb(54,140,120,175);
                ink=Color.FromArgb(132,120,154);
            } else if(Variant==ViceButtonVariant.Primary) {
                Color left=pressed?Color.FromArgb(230,65,135):hover?Color.FromArgb(255,98,168):Color.FromArgb(255,78,154);
                Color right=pressed?Color.FromArgb(230,120,80):hover?Color.FromArgb(255,156,105):Color.FromArgb(255,138,91);
                using(var glow=new Pen(Color.FromArgb(hover?95:45,255,116,180),2.5f))GdiExtensions.DrawRounded(e.Graphics,glow,new RectangleF(0.5f,0.5f,Width-1.5f,Height-1.5f),10f);
                using(var grad=new LinearGradientBrush(rect,left,right,10f))GdiExtensions.FillRounded(e.Graphics,grad,rect,9f);
                using(var topGlow=new LinearGradientBrush(new RectangleF(0,0,Width,16),Color.FromArgb(65,255,255,255),Color.FromArgb(0,255,255,255),90f)) {
                    using(var clip=GdiExtensions.RoundedRect(rect,9f)) {
                        var st=e.Graphics.Save();e.Graphics.SetClip(clip);e.Graphics.FillRectangle(topGlow,0,0,Width,16);e.Graphics.Restore(st);
                    }
                }
                borderColor=Color.FromArgb(190,255,205,228);
                ink=Color.FromArgb(28,12,40);
            } else if(Variant==ViceButtonVariant.Warning) {
                int alpha=pressed?195:hover?180:155;
                using(var bg=new SolidBrush(Color.FromArgb(alpha,76,48,18)))GdiExtensions.FillRounded(e.Graphics,bg,rect,9f);
                borderColor=Color.FromArgb(hover?240:185,255,210,120);
                ink=Color.FromArgb(255,232,175);
            } else if(Variant==ViceButtonVariant.Cyan) {
                int alpha=pressed?185:hover?175:145;
                using(var bg=new SolidBrush(Color.FromArgb(alpha,22,42,56)))GdiExtensions.FillRounded(e.Graphics,bg,rect,9f);
                borderColor=Color.FromArgb(hover?220:135,88,236,222);
                ink=Color.FromArgb(182,250,244);
            } else {
                int alpha=pressed?185:hover?175:145;
                using(var bg=new SolidBrush(Color.FromArgb(alpha,33,23,58)))GdiExtensions.FillRounded(e.Graphics,bg,rect,9f);
                borderColor=Color.FromArgb(hover?185:95,212,155,235);
                ink=Color.FromArgb(238,228,250);
            }
            using(var border=new Pen(borderColor,1f))GdiExtensions.DrawRounded(e.Graphics,border,rect,9f);
            TextRenderer.DrawText(e.Graphics,Text,Font,ClientRectangle,ink,TextFormatFlags.HorizontalCenter|TextFormatFlags.VerticalCenter|TextFormatFlags.SingleLine|TextFormatFlags.NoPrefix);
            if(Focused&&Enabled)ControlPaint.DrawFocusRectangle(e.Graphics,Rectangle.Inflate(ClientRectangle,-6,-6),ink,Color.FromArgb(30,20,48));
        }
    }

    sealed class WindowControlButton:Control {
        readonly bool isClose;
        bool hover,pressed;
        public WindowControlButton(bool close) {
            isClose=close;
            SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.OptimizedDoubleBuffer,true);
            BackColor=Color.FromArgb(26,14,48);
            Cursor=Cursors.Hand;
            Size=new Size(30,26);
        }
        protected override void OnPaintBackground(PaintEventArgs e) {}
        protected override void OnMouseEnter(EventArgs e){hover=true;Invalidate();base.OnMouseEnter(e);}
        protected override void OnMouseLeave(EventArgs e){hover=pressed=false;Invalidate();base.OnMouseLeave(e);}
        protected override void OnMouseDown(MouseEventArgs e){pressed=true;Invalidate();base.OnMouseDown(e);}
        protected override void OnMouseUp(MouseEventArgs e){pressed=false;Invalidate();base.OnMouseUp(e);}
        protected override void OnPaint(PaintEventArgs e) {
            var form=FindForm() as SetupForm;
            if(form!=null)form.PaintSurfaceBehind(e.Graphics,this);
            else using(var bg=new SolidBrush(BackColor))e.Graphics.FillRectangle(bg,ClientRectangle);

            e.Graphics.SmoothingMode=SmoothingMode.AntiAlias;
            var rect=new RectangleF(0.5f,0.5f,Width-1.5f,Height-1.5f);
            Color fill=hover
                ?(isClose?Color.FromArgb(pressed?235:205,232,68,116):Color.FromArgb(pressed?150:115,44,24,72))
                :Color.FromArgb(80,22,12,42);
            Color border=hover
                ?(isClose?Color.FromArgb(220,255,140,175):Color.FromArgb(145,255,255,255))
                :Color.FromArgb(75,255,255,255);
            using(var b=new SolidBrush(fill))GdiExtensions.FillRounded(e.Graphics,b,rect,7f);
            using(var p=new Pen(border,1f))GdiExtensions.DrawRounded(e.Graphics,p,rect,7f);
            using(var glyph=new Pen(Color.FromArgb(245,240,252),1.7f)) {
                glyph.StartCap=glyph.EndCap=LineCap.Round;
                float cx=Width/2f,cy=Height/2f;
                if(isClose) {
                    e.Graphics.DrawLine(glyph,cx-4.5f,cy-4.5f,cx+4.5f,cy+4.5f);
                    e.Graphics.DrawLine(glyph,cx+4.5f,cy-4.5f,cx-4.5f,cy+4.5f);
                } else {
                    e.Graphics.DrawLine(glyph,cx-5f,cy+2f,cx+5f,cy+2f);
                }
            }
        }
    }

    sealed class SetupForm:Form {
        const int CompactHeight=622;
        const int ExpandedHeight=778;
        const int HeaderHeight=174;

        readonly string rootPackage;
        readonly InstallerEngine engine;
        readonly InputWell inputWell=new InputWell();
        readonly TextBox folder=new TextBox();
        readonly ViceButton dropBtn=new ViceButton(),browse=new ViceButton(),install=new ViceButton(),remove=new ViceButton(),fixVodka=new ViceButton(),testSpeaker=new ViceButton();
        readonly ContextMenuStrip folderMenu=new ContextMenuStrip();
        readonly GlassCard folderCard=new GlassCard(),statusCard=new GlassCard(),detailsCard=new GlassCard();
        readonly LauncherBadge badge=new LauncherBadge();
        readonly AccentStrip statusAccent=new AccentStrip();
        readonly Label status=new Label();
        readonly TextBox details=new TextBox();
        readonly LinkLabel detailToggle=new LinkLabel();
        readonly NeonProgressBar progress=new NeonProgressBar();
        readonly GlassCard footer=new GlassCard();
        readonly WindowControlButton minBtn=new WindowControlButton(false),closeBtn=new WindowControlButton(true);
        readonly Timer refresh=new Timer();
        Bitmap backdropCache;
        bool busy,hasResult;

        readonly Color ink=Color.FromArgb(244,238,255),accent=Color.FromArgb(255,104,176);
        readonly Color muted=Color.FromArgb(180,168,205),success=Color.FromArgb(114,240,220),errorColor=Color.FromArgb(255,134,172),warningColor=Color.FromArgb(255,210,120);

        public SetupForm(string packageRoot) {
            rootPackage=packageRoot;
            engine=new InstallerEngine(packageRoot);
            SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.OptimizedDoubleBuffer|ControlStyles.ResizeRedraw,true);
            Text="Police Radio DS4 - Setup";
            FormBorderStyle=FormBorderStyle.None;
            StartPosition=FormStartPosition.CenterScreen;
            ClientSize=new Size(800,CompactHeight);
            AutoScaleMode=AutoScaleMode.Dpi;
            Font=new Font("Segoe UI",10);
            BackColor=Color.FromArgb(14,10,28);
            ForeColor=ink;
            AllowDrop=true;

            minBtn.Location=new Point(722,12);minBtn.TabStop=false;
            closeBtn.Location=new Point(758,12);closeBtn.TabStop=false;
            minBtn.Click+=delegate{WindowState=FormWindowState.Minimized;};
            closeBtn.Click+=delegate{Close();};
            Controls.Add(minBtn);Controls.Add(closeBtn);

            // Card 1: Target launcher or mod folder
            folderCard.Location=new Point(28,186);
            folderCard.Size=new Size(744,122);
            folderCard.Anchor=AnchorStyles.Top|AnchorStyles.Left|AnchorStyles.Right;
            folderCard.Controls.Add(new Label{
                Text="Target launcher or mod folder",UseMnemonic=false,
                Location=new Point(18,14),Size=new Size(460,24),
                BackColor=Color.Transparent,ForeColor=ink,Font=new Font("Segoe UI Semibold",11f)
            });
            badge.Location=new Point(588,14);badge.Size=new Size(138,24);badge.Text="SELECT FOLDER";
            badge.Anchor=AnchorStyles.Top|AnchorStyles.Right;
            folderCard.Controls.Add(badge);

            inputWell.Location=new Point(18,44);inputWell.Size=new Size(592,40);
            inputWell.Anchor=AnchorStyles.Top|AnchorStyles.Left|AnchorStyles.Right;
            folder.Location=new Point(12,10);folder.Size=new Size(534,22);
            folder.Anchor=AnchorStyles.Top|AnchorStyles.Left|AnchorStyles.Right;
            folder.BorderStyle=BorderStyle.None;
            folder.Font=new Font("Segoe UI",10.5f);folder.TabIndex=0;folder.AccessibleName="Game folder";
            folder.BackColor=Color.FromArgb(13,9,27);folder.ForeColor=ink;
            dropBtn.Text="v";dropBtn.Location=new Point(552,4);dropBtn.Size=new Size(34,32);
            dropBtn.Anchor=AnchorStyles.Top|AnchorStyles.Right;dropBtn.Variant=ViceButtonVariant.Secondary;
            dropBtn.Font=new Font("Segoe UI Semibold",8.5f);dropBtn.TabStop=false;
            dropBtn.Visible=false;
            folderMenu.Renderer=new DarkMenuRenderer();
            folderMenu.BackColor=Color.FromArgb(20,14,38);
            folderMenu.ForeColor=ink;
            dropBtn.Click+=delegate{if(folderMenu.Items.Count>0)folderMenu.Show(inputWell,new Point(0,inputWell.Height+2));};
            inputWell.Controls.Add(folder);
            inputWell.Controls.Add(dropBtn);
            folderCard.Controls.Add(inputWell);

            browse.Text="Browse...";browse.Location=new Point(618,44);browse.Size=new Size(108,40);
            browse.Anchor=AnchorStyles.Top|AnchorStyles.Right;browse.Variant=ViceButtonVariant.Secondary;
            browse.Font=new Font("Segoe UI Semibold",10f);browse.TabIndex=1;
            folderCard.Controls.Add(browse);

            folderCard.Controls.Add(new Label{
                Text="Auto-detected from installed launchers  •  Drag & drop any folder or .exe here",UseMnemonic=false,
                Location=new Point(18,92),Size=new Size(700,20),
                BackColor=Color.Transparent,ForeColor=muted,Font=new Font("Segoe UI",8.75f)
            });
            Controls.Add(folderCard);

            // Card 2: Status & progress
            statusCard.Location=new Point(28,320);
            statusCard.Size=new Size(744,96);
            statusCard.Anchor=AnchorStyles.Top|AnchorStyles.Left|AnchorStyles.Right;
            statusCard.BorderColor=Color.FromArgb(72,96,225,215);
            statusAccent.Location=new Point(16,14);statusAccent.Size=new Size(6,44);
            statusCard.Controls.Add(statusAccent);

            status.Location=new Point(32,12);status.Size=new Size(694,48);
            status.Anchor=AnchorStyles.Top|AnchorStyles.Left|AnchorStyles.Right;
            status.BackColor=Color.Transparent;status.ForeColor=muted;status.UseMnemonic=false;
            status.Font=new Font("Segoe UI",9.75f);
            status.TextAlign=ContentAlignment.MiddleLeft;
            statusCard.Controls.Add(status);

            progress.Location=new Point(18,70);progress.Size=new Size(708,10);
            progress.Anchor=AnchorStyles.Top|AnchorStyles.Left|AnchorStyles.Right;
            statusCard.Controls.Add(progress);
            Controls.Add(statusCard);

            // Action Buttons
            install.Text="Install mod";install.Location=new Point(28,430);install.Size=new Size(364,46);
            install.Variant=ViceButtonVariant.Primary;install.Font=new Font("Segoe UI Semibold",11f);install.TabIndex=2;
            remove.Text="Remove mod";remove.Location=new Point(408,430);remove.Size=new Size(364,46);
            remove.Variant=ViceButtonVariant.Secondary;remove.Font=new Font("Segoe UI Semibold",11f);remove.TabIndex=3;
            Controls.Add(install);Controls.Add(remove);

            fixVodka.Text="Fix VODKA xinput1_4.dll";fixVodka.Location=new Point(28,486);fixVodka.Size=new Size(364,38);
            fixVodka.Variant=ViceButtonVariant.Warning;fixVodka.Font=new Font("Segoe UI Semibold",9.5f);fixVodka.TabIndex=4;
            testSpeaker.Text="Test DS4 speaker (BT)";testSpeaker.Location=new Point(408,486);testSpeaker.Size=new Size(364,38);
            testSpeaker.Variant=ViceButtonVariant.Cyan;testSpeaker.Font=new Font("Segoe UI Semibold",9.5f);testSpeaker.TabIndex=5;
            Controls.Add(fixVodka);Controls.Add(testSpeaker);

            // Details toggle & expandable drawer
            detailToggle.Text="+ Show details";detailToggle.AutoSize=true;detailToggle.Location=new Point(30,536);
            detailToggle.BackColor=Color.Transparent;detailToggle.LinkColor=success;detailToggle.ActiveLinkColor=accent;
            detailToggle.LinkBehavior=LinkBehavior.HoverUnderline;detailToggle.TabIndex=6;
            Controls.Add(detailToggle);

            detailsCard.Location=new Point(28,566);detailsCard.Size=new Size(744,148);
            detailsCard.Anchor=AnchorStyles.Top|AnchorStyles.Left|AnchorStyles.Right;
            detailsCard.FillColor=Color.FromArgb(195,12,8,26);
            detailsCard.BorderColor=Color.FromArgb(68,160,140,210);
            detailsCard.Padding=new Padding(12);
            detailsCard.Visible=false;
            details.Multiline=true;details.ReadOnly=true;details.ScrollBars=ScrollBars.Vertical;details.WordWrap=true;
            details.Dock=DockStyle.Fill;details.BorderStyle=BorderStyle.None;
            details.Font=new Font("Consolas",9f);details.BackColor=Color.FromArgb(12,8,26);details.ForeColor=ink;
            details.TabStop=true;details.AccessibleName="Operation details";
            detailsCard.Controls.Add(details);
            Controls.Add(detailsCard);

            // Translucent Glass Footer
            footer.Dock=DockStyle.Bottom;footer.Height=46;footer.Radius=0f;
            footer.FillColor=Color.FromArgb(165,12,8,24);
            footer.BorderColor=Color.FromArgb(55,255,140,205);
            footer.SpecularColor=Color.FromArgb(0,255,255,255);
            footer.Paint+=delegate(object sender,PaintEventArgs e) {
                using(var noteFont=new Font("Segoe UI",8.75f)) {
                    TextRenderer.DrawText(e.Graphics,"Settings & other mods preserved  •  No drivers installed",noteFont,
                        new Rectangle(300,0,footer.Width-328,footer.Height),Color.FromArgb(162,150,190),
                        TextFormatFlags.Right|TextFormatFlags.VerticalCenter|TextFormatFlags.SingleLine|TextFormatFlags.NoPrefix);
                }
            };
            var manual=new LinkLabel{Text="Manual copy",AutoSize=true,Location=new Point(28,14),BackColor=Color.Transparent,LinkColor=success,ActiveLinkColor=accent,LinkBehavior=LinkBehavior.HoverUnderline,TabIndex=7};
            var guide=new LinkLabel{Text="Installation guide",AutoSize=true,Location=new Point(136,14),BackColor=Color.Transparent,LinkColor=success,ActiveLinkColor=accent,LinkBehavior=LinkBehavior.HoverUnderline,TabIndex=8};
            footer.Controls.Add(manual);footer.Controls.Add(guide);
            Controls.Add(footer);

            // Events
            MouseDown+=delegate(object sender,MouseEventArgs e) {
                if(e.Button==MouseButtons.Left&&e.Y<=HeaderHeight) {
                    NativeWindowTheme.ReleaseCapture();
                    NativeWindowTheme.SendMessage(Handle,NativeWindowTheme.WM_NCLBUTTONDOWN,new IntPtr(NativeWindowTheme.HTCAPTION),IntPtr.Zero);
                }
            };
            DragEnter+=delegate(object sender,DragEventArgs e){if(e.Data.GetDataPresent(DataFormats.FileDrop))e.Effect=DragDropEffects.Copy;};
            DragDrop+=delegate(object sender,DragEventArgs e){var items=e.Data.GetData(DataFormats.FileDrop) as string[];if(items!=null&&items.Length>0)folder.Text=items[0];};
            browse.Click+=delegate {
                using(var picker=new FolderBrowserDialog()) {
                    picker.Description="Select the game folder or the folder containing ViceHook.dll";picker.ShowNewFolderButton=false;
                    var inspection=InstallerEngine.Inspect(folder.Text);if(Directory.Exists(inspection.Root))picker.SelectedPath=inspection.Root;
                    if(picker.ShowDialog(this)==DialogResult.OK)folder.Text=picker.SelectedPath;
                }
            };
            folder.TextChanged+=delegate{hasResult=false;RefreshState();};
            install.Click+=async delegate{await RunOperation("Install");};
            remove.Click+=async delegate{await RunOperation("Uninstall");};
            fixVodka.Click+=delegate{FixVodkaProxy();};
            testSpeaker.Click+=async delegate{await RunSpeakerTest();};
            detailToggle.LinkClicked+=delegate{SetDetailsExpanded(!detailsCard.Visible);};
            manual.LinkClicked+=delegate{MessageBox.Show(this,"1. Close the game.\n2. Copy the contents of this release's mods folder into your actual loader folder.\n3. If settings.json does not exist, copy settings.example.json to settings.json inside PoliceRadioDS4 in that folder.\n\nKeep an existing settings.json when updating.","Manual installation",MessageBoxButtons.OK,MessageBoxIcon.Information);};
            guide.LinkClicked+=delegate{try{Process.Start(new ProcessStartInfo("https://github.com/fabricioply/police-radio-ds4/blob/main/docs/INSTALLATION.md"){UseShellExecute=true});}catch(Exception){ShowStatus("Could not open the guide. Read docs/INSTALLATION.md in this release.",muted,muted);}};
            FormClosing+=delegate(object sender,FormClosingEventArgs close){if(busy&&close.CloseReason==CloseReason.UserClosing){close.Cancel=true;ShowStatus("An operation is still running. Wait for its result before closing.",muted,muted);}};

            PopulateDiscoveredFolders();
            refresh.Interval=1000;refresh.Tick+=delegate{if(!busy)RefreshState();};refresh.Start();
            RefreshState();
        }

        protected override void OnHandleCreated(EventArgs e) {
            base.OnHandleCreated(e);
            NativeWindowTheme.Apply(Handle);
        }

        protected override void OnResize(EventArgs e) {
            base.OnResize(e);
            if(backdropCache!=null) { backdropCache.Dispose(); backdropCache=null; }
        }

        void EnsureBackdrop() {
            int w=Math.Max(1,ClientSize.Width);
            int h=Math.Max(1,ClientSize.Height);
            if(backdropCache!=null&&backdropCache.Width==w&&backdropCache.Height==h)return;
            if(backdropCache!=null)backdropCache.Dispose();
            backdropCache=new Bitmap(w,h,System.Drawing.Imaging.PixelFormat.Format32bppPArgb);
            using(var g=Graphics.FromImage(backdropCache)) {
                RenderBackdrop(g,w,h);
            }
        }

        public void PaintSurfaceBehind(Graphics g,Control child) {
            EnsureBackdrop();
            int ox=0,oy=0;
            Control cur=child;
            GlassCard parentCard=null;
            InputWell parentWell=null;
            while(cur!=null&&cur!=this) {
                ox+=cur.Left;
                oy+=cur.Top;
                cur=cur.Parent;
                if(cur is InputWell&&parentWell==null)parentWell=cur as InputWell;
                if(cur is GlassCard&&parentCard==null)parentCard=cur as GlassCard;
            }
            var dest=new Rectangle(0,0,child.Width,child.Height);
            var src=new Rectangle(ox,oy,child.Width,child.Height);
            g.DrawImage(backdropCache,dest,src,GraphicsUnit.Pixel);
            if(parentCard!=null) {
                using(var cardFill=new SolidBrush(parentCard.FillColor))g.FillRectangle(cardFill,dest);
                Color specColor=parentCard.SpecularColor;
                if(parentCard.Radius>0f&&specColor.A>0) {
                    int relTop=child.Parent==parentCard?child.Top:(child.Top+(child.Parent!=null?child.Parent.Top:0));
                    int specH=Math.Min(26,parentCard.Height)-relTop;
                    if(specH>0) {
                        using(var spec=new LinearGradientBrush(new RectangleF(0,-relTop,child.Width,Math.Min(26,parentCard.Height)),specColor,Color.FromArgb(0,255,255,255),90f)) {
                            g.FillRectangle(spec,0,0,child.Width,specH);
                        }
                    }
                }
            }
            if(parentWell!=null) {
                using(var wellFill=new SolidBrush(parentWell.FillColor))g.FillRectangle(wellFill,dest);
            }
        }

        protected override void OnPaintBackground(PaintEventArgs e) {
            EnsureBackdrop();
            e.Graphics.DrawImageUnscaled(backdropCache,0,0);
        }

        static void RenderBackdrop(Graphics g,int width,int height) {
            g.SmoothingMode=SmoothingMode.AntiAlias;
            g.TextRenderingHint=TextRenderingHint.ClearTypeGridFit;

            var fullRect=new Rectangle(0,0,width,height);
            using(var skyBg=new LinearGradientBrush(fullRect,Color.FromArgb(26,14,48),Color.FromArgb(10,8,22),90f)) {
                g.FillRectangle(skyBg,fullRect);
            }
            using(var pinkGlow=new GraphicsPath()) {
                pinkGlow.AddEllipse(-120,120,480,420);
                using(var pgb=new PathGradientBrush(pinkGlow)) {
                    pgb.CenterColor=Color.FromArgb(34,255,80,165);
                    pgb.SurroundColors=new[]{Color.FromArgb(0,255,80,165)};
                    g.FillPath(pgb,pinkGlow);
                }
            }
            using(var cyanGlow=new GraphicsPath()) {
                cyanGlow.AddEllipse(width-380,height-360,520,460);
                using(var cgb=new PathGradientBrush(cyanGlow)) {
                    cgb.CenterColor=Color.FromArgb(28,55,228,215);
                    cgb.SurroundColors=new[]{Color.FromArgb(0,55,228,215)};
                    g.FillPath(cgb,cyanGlow);
                }
            }

            var headerRect=new RectangleF(0,0,width,HeaderHeight);
            using(var sunset=new LinearGradientBrush(headerRect,Color.FromArgb(46,16,74),Color.FromArgb(255,134,108),90f)) {
                var blend=new ColorBlend(5);
                blend.Colors=new[]{
                    Color.FromArgb(44,18,74),
                    Color.FromArgb(128,42,118),
                    Color.FromArgb(236,86,154),
                    Color.FromArgb(255,144,108),
                    Color.FromArgb(255,204,136)
                };
                blend.Positions=new[]{0f,0.30f,0.62f,0.84f,1f};
                sunset.InterpolationColors=blend;
                g.FillRectangle(sunset,headerRect);
            }
            using(var aquaWash=new LinearGradientBrush(new RectangleF(width*0.32f,0,width*0.68f,HeaderHeight),Color.FromArgb(0,72,226,214),Color.FromArgb(115,82,235,222),16f)) {
                g.FillRectangle(aquaWash,width*0.32f,0,width*0.68f,HeaderHeight);
            }

            using(var c1=new SolidBrush(Color.FromArgb(36,255,215,235)))GdiExtensions.FillRounded(g,c1,new RectangleF(240,36,190,14),7f);
            using(var c2=new SolidBrush(Color.FromArgb(28,170,250,244)))GdiExtensions.FillRounded(g,c2,new RectangleF(370,64,220,11),5.5f);
            using(var c3=new SolidBrush(Color.FromArgb(26,255,220,175)))GdiExtensions.FillRounded(g,c3,new RectangleF(40,126,260,12),6f);

            float sunX=568f,sunY=20f,sunD=132f;
            using(var haloPath=new GraphicsPath()) {
                haloPath.AddEllipse(sunX-44f,sunY-40f,sunD+88f,sunD+88f);
                using(var halo=new PathGradientBrush(haloPath)) {
                    halo.CenterColor=Color.FromArgb(115,255,205,135);
                    halo.SurroundColors=new[]{Color.FromArgb(0,255,120,180)};
                    g.FillPath(halo,haloPath);
                }
            }
            using(var sunBrush=new LinearGradientBrush(new RectangleF(sunX,sunY,sunD,sunD),Color.FromArgb(235,255,232,145),Color.FromArgb(225,255,96,158),90f)) {
                g.FillEllipse(sunBrush,sunX,sunY,sunD,sunD);
            }
            using(var slice=new SolidBrush(Color.FromArgb(65,165,68,125))) {
                g.FillRectangle(slice,sunX+6f,sunY+92f,sunD-12f,3f);
                g.FillRectangle(slice,sunX+12f,sunY+104f,sunD-24f,4f);
                g.FillRectangle(slice,sunX+22f,sunY+116f,sunD-44f,5f);
            }

            int[] farTowers=new[]{430,20,46, 458,24,58, 490,18,42, 514,28,68, 550,22,50, 580,26,74, 614,20,46, 642,30,62, 680,22,52, 712,26,64, 746,28,48};
            using(var farBrush=new SolidBrush(Color.FromArgb(88,52,28,84))) {
                for(int i=0;i<farTowers.Length;i+=3) {
                    int bx=farTowers[i],bw=farTowers[i+1],bh=farTowers[i+2];
                    g.FillRectangle(farBrush,bx,144-bh,bw,bh);
                }
            }
            int[] nearTowers=new[]{452,18,44, 480,22,64, 510,16,52, 536,24,78, 568,18,54, 594,22,70, 624,26,86, 658,20,58, 686,24,72, 720,22,62, 750,26,50};
            using(var nearBrush=new SolidBrush(Color.FromArgb(165,30,16,56)))
            using(var winPink=new SolidBrush(Color.FromArgb(130,255,140,200)))
            using(var winCyan=new SolidBrush(Color.FromArgb(135,102,245,234))) {
                for(int i=0;i<nearTowers.Length;i+=3) {
                    int bx=nearTowers[i],bw=nearTowers[i+1],bh=nearTowers[i+2];
                    int by=144-bh;
                    g.FillRectangle(nearBrush,bx,by,bw,bh);
                    if(bh>=70)g.FillRectangle(nearBrush,bx+bw/2-1,by-9,2,9);
                    for(int wy=by+7;wy<136;wy+=9) {
                        for(int wx=bx+4;wx<bx+bw-5;wx+=6) {
                            if(((wx+wy)%5)==0)g.FillRectangle(((wx+wy)%2)==0?winCyan:winPink,wx,wy,2.5f,3.5f);
                        }
                    }
                }
            }

            using(var ocean=new LinearGradientBrush(new RectangleF(0,142,width,34),Color.FromArgb(180,38,18,68),Color.FromArgb(255,22,12,42),90f)) {
                g.FillRectangle(ocean,0,142,width,34);
            }
            using(var refLine=new SolidBrush(Color.FromArgb(75,255,180,140))) {
                g.FillRectangle(refLine,592,146,84,2f);
                g.FillRectangle(refLine,604,151,60,2f);
                g.FillRectangle(refLine,616,156,36,2f);
            }
            using(var fadeOut=new LinearGradientBrush(new RectangleF(0,146,width,34),Color.FromArgb(0,14,10,28),Color.FromArgb(255,14,10,28),90f)) {
                g.FillRectangle(fadeOut,0,146,width,34);
            }

            DrawPalm(g,710f,56f,0.96f,Color.FromArgb(215,24,12,42));
            DrawPalm(g,658f,90f,0.66f,Color.FromArgb(165,32,16,54));

            var pillRect=new RectangleF(28,20,296,24);
            using(var pillBg=new SolidBrush(Color.FromArgb(140,22,12,42)))GdiExtensions.FillRounded(g,pillBg,pillRect,12f);
            using(var pillPen=new Pen(Color.FromArgb(145,92,238,225),1f))GdiExtensions.DrawRounded(g,pillPen,pillRect,12f);
            using(var pillFont=new Font("Segoe UI Semibold",8f)) {
                TextRenderer.DrawText(g,"v0.8.0-alpha.1  •  LARP / VODKA / VICEHOOK",pillFont,Rectangle.Round(pillRect),Color.FromArgb(168,248,242),TextFormatFlags.HorizontalCenter|TextFormatFlags.VerticalCenter|TextFormatFlags.SingleLine|TextFormatFlags.NoPrefix);
            }

            using(var titleFont=new Font("Impact",31f)) {
                g.DrawString("POLICE RADIO DS4",titleFont,new SolidBrush(Color.FromArgb(130,22,10,42)),29f,53f);
                g.DrawString("POLICE RADIO DS4",titleFont,new SolidBrush(Color.FromArgb(85,255,80,165)),26.5f,50.5f);
                using(var titleGrad=new LinearGradientBrush(new RectangleF(26,50,420,56),Color.FromArgb(255,248,255),Color.FromArgb(255,212,238),90f)) {
                    g.DrawString("POLICE RADIO DS4",titleFont,titleGrad,27f,51f);
                }
            }
            using(var subFont=new Font("Segoe UI Semibold",9.5f)) {
                g.DrawString("DUALSHOCK 4 SCANNER AUDIO  •  BLUETOOTH & USB",subFont,new SolidBrush(Color.FromArgb(225,245,222,248)),30f,112f);
            }

            using(var framePen=new Pen(Color.FromArgb(95,255,134,196),1f)) {
                g.DrawRectangle(framePen,0.5f,0.5f,width-1f,height-1f);
            }
        }

        static void DrawPalm(Graphics g,float cx,float cy,float scale,Color color) {
            using(var trunk=new Pen(color,6.5f*scale)) {
                trunk.StartCap=trunk.EndCap=LineCap.Round;
                g.DrawBezier(trunk,cx+24f*scale,cy+128f*scale,cx+12f*scale,cy+72f*scale,cx+4f*scale,cy+34f*scale,cx,cy);
            }
            using(var frond=new Pen(color,4.4f*scale)) {
                frond.StartCap=frond.EndCap=LineCap.Round;
                g.DrawBezier(frond,cx,cy,cx-34f*scale,cy-18f*scale,cx-68f*scale,cy-8f*scale,cx-96f*scale,cy+18f*scale);
                g.DrawBezier(frond,cx,cy,cx-32f*scale,cy-4f*scale,cx-62f*scale,cy+14f*scale,cx-76f*scale,cy+44f*scale);
                g.DrawBezier(frond,cx,cy,cx-8f*scale,cy-30f*scale,cx-38f*scale,cy-38f*scale,cx-62f*scale,cy-28f*scale);
                g.DrawBezier(frond,cx,cy,cx+26f*scale,cy-26f*scale,cx+58f*scale,cy-22f*scale,cx+84f*scale,cy-2f*scale);
                g.DrawBezier(frond,cx,cy,cx+36f*scale,cy-4f*scale,cx+64f*scale,cy+14f*scale,cx+78f*scale,cy+42f*scale);
                g.DrawBezier(frond,cx,cy,cx+6f*scale,cy-26f*scale,cx+10f*scale,cy-44f*scale,cx-2f*scale,cy-54f*scale);
                g.DrawBezier(frond,cx,cy,cx+16f*scale,cy+8f*scale,cx+30f*scale,cy+28f*scale,cx+34f*scale,cy+52f*scale);
            }
        }

        void SetDetailsExpanded(bool expanded) {
            if(detailsCard.Visible==expanded)return;
            detailsCard.Visible=expanded;
            detailToggle.Text=expanded?"- Hide details":"+ Show details";
            ClientSize=new Size(Width,expanded?ExpandedHeight:CompactHeight);
            Invalidate(true);
        }

        void PopulateDiscoveredFolders() {
            try {
                var discovered=InstallerEngine.DiscoverInstallations(rootPackage);
                folderMenu.Items.Clear();
                foreach(var entry in discovered) {
                    string rootPath=entry.Root;
                    string label=entry.LauncherKind+"  —  "+rootPath;
                    var item=new ToolStripMenuItem(label);
                    item.ForeColor=ink;
                    item.Click+=delegate{folder.Text=rootPath;};
                    folderMenu.Items.Add(item);
                }
                dropBtn.Visible=folderMenu.Items.Count>0;
                if(discovered.Count>0&&String.IsNullOrWhiteSpace(folder.Text))folder.Text=discovered[0].Root;
            }catch{}
        }

        void UpdateBadge(FolderInspection inspection) {
            string text;Color fill,border,inkCol;
            if(!inspection.Valid) {
                text="SELECT FOLDER";
                fill=Color.FromArgb(120,38,28,68);
                border=Color.FromArgb(90,184,173,204);
                inkCol=muted;
            } else if(inspection.LauncherKind=="VODKA") {
                text="VODKA DETECTED";
                fill=Color.FromArgb(145,18,52,66);
                border=Color.FromArgb(180,68,236,222);
                inkCol=Color.FromArgb(172,252,245);
            } else if(inspection.LauncherKind=="LARP") {
                text="LARP DETECTED";
                fill=Color.FromArgb(145,68,24,62);
                border=Color.FromArgb(190,255,116,184);
                inkCol=Color.FromArgb(255,204,232);
            } else {
                text="VICEHOOK READY";
                fill=Color.FromArgb(145,42,28,74);
                border=Color.FromArgb(165,172,135,255);
                inkCol=Color.FromArgb(228,214,255);
            }
            if(badge.Text==text&&badge.FillColor==fill&&badge.BorderColor==border&&badge.InkColor==inkCol)return;
            badge.Text=text;badge.FillColor=fill;badge.BorderColor=border;badge.InkColor=inkCol;
            badge.Invalidate();
        }

        void ShowStatus(string message,Color color,Color accentColor) {
            if(status.Text!=message)status.Text=message;
            if(status.ForeColor!=color)status.ForeColor=color;
            if(statusAccent.BarColor!=accentColor) {
                statusAccent.BarColor=accentColor;
                statusAccent.Invalidate();
            }
        }

        void RefreshState() {
            var inspection=InstallerEngine.Inspect(folder.Text);
            string installLabel=inspection.Installed?"Update mod":"Install mod";
            if(install.Text!=installLabel)install.Text=installLabel;
            bool canInstall=!busy&&inspection.Valid&&inspection.HasLoader;
            bool canRemove=!busy&&inspection.Valid&&inspection.Installed;
            bool canFix=!busy&&!String.IsNullOrEmpty(inspection.VodkaXInputConflictPath);
            if(install.Enabled!=canInstall)install.Enabled=canInstall;
            if(remove.Enabled!=canRemove)remove.Enabled=canRemove;
            if(fixVodka.Enabled!=canFix)fixVodka.Enabled=canFix;
            if(testSpeaker.Enabled!=!busy)testSpeaker.Enabled=!busy;
            if(browse.Enabled!=!busy)browse.Enabled=!busy;
            if(folder.Enabled!=!busy)folder.Enabled=!busy;
            UpdateBadge(inspection);
            if(!hasResult&&!busy) {
                if(!String.IsNullOrEmpty(inspection.Warning)) {
                    ShowStatus(inspection.Message+Environment.NewLine+inspection.Warning,warningColor,warningColor);
                } else {
                    Color c=inspection.Valid?success:muted;
                    ShowStatus(inspection.Message,c,inspection.Valid?success:Color.FromArgb(150,120,210));
                }
            }
        }

        void FixVodkaProxy() {
            var inspection=InstallerEngine.Inspect(folder.Text);
            if(String.IsNullOrEmpty(inspection.VodkaXInputConflictPath))return;
            var confirm=MessageBox.Show(this,"Rename conflicting proxy to .bak?\n\n"+inspection.VodkaXInputConflictPath+"\n\nVODKA loads mods\\ViceHook.dll natively and does not need xinput1_4.dll.",
                "Fix VODKA xinput1_4.dll conflict",MessageBoxButtons.YesNo,MessageBoxIcon.Question);
            if(confirm!=DialogResult.Yes)return;
            try {
                string backup=InstallerEngine.DisableVodkaXInputProxy(inspection.VodkaXInputConflictPath);
                hasResult=true;details.AppendText("Renamed conflicting proxy to: "+backup+Environment.NewLine);
                ShowStatus("Renamed conflicting xinput1_4.dll to .bak.",success,success);
            }catch(Exception error){
                hasResult=true;details.AppendText(error.Message+Environment.NewLine);SetDetailsExpanded(true);
                ShowStatus("Could not rename xinput1_4.dll (close VODKA first).",errorColor,errorColor);
            }finally{RefreshState();}
        }

        void AppendLog(string line) {
            if(IsDisposed||!IsHandleCreated)return;
            try{BeginInvoke(new Action(delegate{if(!IsDisposed)details.AppendText(line+Environment.NewLine);}));}catch(InvalidOperationException){}
        }

        async Task RunSpeakerTest() {
            if(busy)return;
            busy=true;hasResult=false;details.Clear();RefreshState();progress.Marquee=true;
            ShowStatus("Sending test tone to Bluetooth DS4 speaker...",muted,accent);
            try {
                var result=await Task.Run(delegate{return engine.RunSpeakerTest(AppendLog);});
                hasResult=true;progress.Marquee=false;
                if(result.ExitCode==0){progress.Value=100;ShowStatus("DS4 speaker test tone sent! Did you hear the beep?",success,success);}
                else{progress.Value=0;SetDetailsExpanded(true);ShowStatus("Speaker test did not complete. Check the details below.",errorColor,errorColor);}
            }catch(Exception error){hasResult=true;progress.Marquee=false;progress.Value=0;details.AppendText(error.Message+Environment.NewLine);SetDetailsExpanded(true);ShowStatus(error.Message,errorColor,errorColor);}
            finally{busy=false;progress.Marquee=false;RefreshState();}
        }

        async Task RunOperation(string operation) {
            var inspection=InstallerEngine.Inspect(folder.Text);if(!inspection.Valid||busy)return;
            busy=true;hasResult=false;details.Clear();RefreshState();progress.Marquee=true;
            ShowStatus(operation=="Install"?"Installing... Your existing settings will be kept.":"Removing the mod... Your settings will be kept.",muted,accent);
            try {
                var result=await Task.Run(delegate{return engine.Run(operation,inspection.ModDirectory,AppendLog);});
                hasResult=true;progress.Marquee=false;
                if(result.ExitCode==0){
                    progress.Value=100;
                    if(operation=="Install"&&result.Output.IndexOf("WARNING:",StringComparison.OrdinalIgnoreCase)>=0){
                        SetDetailsExpanded(true);
                        ShowStatus("Installed with warning — see details below.",warningColor,warningColor);
                    } else {
                        ShowStatus(operation=="Install"?"Installed. Start the game and press Home for settings.":"Mod removed. Your settings and backups were kept.",success,success);
                    }
                }
                else{progress.Value=0;SetDetailsExpanded(true);ShowStatus("The operation failed. Check the details below, then try again.",errorColor,errorColor);}
            }catch(Exception error){hasResult=true;progress.Marquee=false;progress.Value=0;details.AppendText(error.Message+Environment.NewLine);SetDetailsExpanded(true);ShowStatus(error.Message,errorColor,errorColor);}
            finally{busy=false;progress.Marquee=false;RefreshState();}
        }

        public void SavePreview(string file) {
            refresh.Stop();
            folder.Text=@"D:\Games\VODKA";
            dropBtn.Visible=true;
            hasResult=true;
            ShowStatus("VODKA folder found. Ready to install.",success,success);
            badge.Text="VODKA DETECTED";
            badge.FillColor=Color.FromArgb(145,18,52,66);
            badge.BorderColor=Color.FromArgb(180,68,236,222);
            badge.InkColor=Color.FromArgb(172,252,245);
            install.Enabled=true;remove.Enabled=false;fixVodka.Enabled=false;testSpeaker.Enabled=true;
            progress.Value=72;
            // Render only this synthetic form; never capture the user's desktop.
            ShowInTaskbar=false;StartPosition=FormStartPosition.Manual;Location=new Point(-32000,-32000);Opacity=0;
            Show();PerformLayout();Application.DoEvents();
            using(var image=new Bitmap(Width,Height)){DrawToBitmap(image,new Rectangle(0,0,Width,Height));image.Save(file,System.Drawing.Imaging.ImageFormat.Png);}
            Hide();
        }

        protected override void Dispose(bool disposing) {
            if(disposing) {
                refresh.Dispose();
                folderMenu.Dispose();
                if(backdropCache!=null) { backdropCache.Dispose(); backdropCache=null; }
            }
            base.Dispose(disposing);
        }
    }

    sealed class DarkMenuRenderer:ToolStripProfessionalRenderer {
        public DarkMenuRenderer():base(new DarkColorTable()) {}
        protected override void OnRenderItemText(ToolStripItemTextRenderEventArgs e) {
            e.TextColor=e.Item.Selected?Color.FromArgb(168,252,245):Color.FromArgb(240,232,252);
            base.OnRenderItemText(e);
        }
    }

    sealed class DarkColorTable:ProfessionalColorTable {
        public override Color MenuItemSelected { get { return Color.FromArgb(52,30,78); } }
        public override Color MenuItemBorder { get { return Color.FromArgb(92,238,225); } }
        public override Color MenuBorder { get { return Color.FromArgb(95,255,134,196); } }
        public override Color ToolStripDropDownBackground { get { return Color.FromArgb(20,14,38); } }
        public override Color ImageMarginGradientBegin { get { return Color.FromArgb(20,14,38); } }
        public override Color ImageMarginGradientMiddle { get { return Color.FromArgb(20,14,38); } }
        public override Color ImageMarginGradientEnd { get { return Color.FromArgb(20,14,38); } }
    }
}
