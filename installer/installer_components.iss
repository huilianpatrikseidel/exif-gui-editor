// ==============================================================================
// EXIF GUI Editor - Fluent UI Reusable Component Library
// ==============================================================================

// --- Dynamic Hover Detection Engine ---

procedure CheckControlHover(AControl: TPanel; ALabel: TLabel; HoverColor, NormalColor: TColor);
var
  Pt: TPoint;
begin
  if (AControl = nil) or (not AControl.Visible) then Exit;
  GetCursorPos(Pt);
  ScreenToClient(AControl.Handle, Pt);

  if (Pt.X >= 0) and (Pt.X < AControl.Width) and (Pt.Y >= 0) and (Pt.Y < AControl.Height) then
  begin
    if AControl.Color <> HoverColor then
    begin
      AControl.Color := HoverColor;
      if ALabel <> nil then ALabel.Color := HoverColor;
    end;
  end
  else
  begin
    if AControl.Color <> NormalColor then
    begin
      AControl.Color := NormalColor;
      if ALabel <> nil then ALabel.Color := NormalColor;
    end;
  end;
end;

// --- Visual Component Factories ---

function CreateFluentButton(Parent: TWinControl; ALeft, ATop, AWidth, AHeight: Integer; CaptionText: String; IsPrimary: Boolean; OnClickProc: TNotifyEvent; var OutPanel: TPanel; var OutLabel: TLabel): TPanel;
var
  BtnBg, TxtColor: TColor;
  IsBold: Boolean;
begin
  if IsPrimary then
  begin
    BtnBg := COLOR_PRIMARY_ACCENT;
    TxtColor := COLOR_TEXT_PRIMARY;
    IsBold := True;
  end
  else
  begin
    BtnBg := COLOR_SEC_BTN;
    TxtColor := COLOR_TEXT_PRIMARY;
    IsBold := False;
  end;

  OutPanel := TPanel.Create(Parent);
  OutPanel.Parent := Parent;
  OutPanel.SetBounds(ALeft, ATop, AWidth, AHeight);
  OutPanel.ParentBackground := False;
  OutPanel.ParentColor := False;
  OutPanel.Color := BtnBg;
  OutPanel.BevelOuter := bvNone;
  OutPanel.Cursor := crHand;
  OutPanel.OnClick := OnClickProc;

  OutLabel := TLabel.Create(Parent);
  OutLabel.Parent := OutPanel;
  OutLabel.Alignment := taCenter;
  OutLabel.AutoSize := False;
  OutLabel.SetBounds(0, ScaleY(8), OutPanel.Width, ScaleY(20));
  OutLabel.Caption := CaptionText;
  OutLabel.Font.Name := FONT_FAMILY;
  OutLabel.Font.Size := 10;
  if IsBold then
    OutLabel.Font.Style := [fsBold]
  else
    OutLabel.Font.Style := [];
  OutLabel.Font.Color := TxtColor;
  OutLabel.Cursor := crHand;
  OutLabel.Transparent := False;
  OutLabel.Color := BtnBg;
  OutLabel.OnClick := OnClickProc;

  ApplyControlRoundedCorners(OutPanel, UI_BTN_RADIUS);
  Result := OutPanel;
end;

function CreateFluentCard(Parent: TWinControl; ALeft, ATop, AWidth, AHeight, Radius: Integer; var OutBorder, OutInner: TPanel): TPanel;
begin
  OutBorder := TPanel.Create(Parent);
  OutBorder.Parent := Parent;
  OutBorder.SetBounds(ALeft, ATop, AWidth, AHeight);
  OutBorder.ParentBackground := False;
  OutBorder.ParentColor := False;
  OutBorder.Color := COLOR_CARD_BORDER;
  OutBorder.BevelOuter := bvNone;

  OutInner := TPanel.Create(Parent);
  OutInner.Parent := OutBorder;
  OutInner.SetBounds(1, 1, OutBorder.Width - 2, OutBorder.Height - 2);
  OutInner.ParentBackground := False;
  OutInner.ParentColor := False;
  OutInner.Color := COLOR_CARD_SURFACE;
  OutInner.BevelOuter := bvNone;

  ApplyControlRoundedCorners(OutBorder, Radius);
  Result := OutInner;
end;

function CreateFluentActionCard(Parent: TWinControl; ALeft, ATop, AWidth, AHeight: Integer;
  GlyphCode: Integer; TitleText, SubText: String; OnClickProc: TNotifyEvent;
  var OutBorder, OutInner: TPanel; var OutIcon: TLabel; var OutTitleLbl, OutSubLbl: TLabel): TPanel;
var
  TextTop, TextHeight: Integer;
begin
  // Outer Border Panel (Interactive selection border)
  OutBorder := TPanel.Create(Parent);
  OutBorder.Parent := Parent;
  OutBorder.SetBounds(ALeft, ATop, AWidth, AHeight);
  OutBorder.ParentBackground := False;
  OutBorder.ParentColor := False;
  OutBorder.Color := COLOR_CARD_BORDER;
  OutBorder.BevelOuter := bvNone;
  OutBorder.Cursor := crHand;
  OutBorder.OnClick := OnClickProc;
  ApplyControlRoundedCorners(OutBorder, 8);

  // Inner Surface Panel
  OutInner := TPanel.Create(Parent);
  OutInner.Parent := OutBorder;
  OutInner.SetBounds(1, 1, OutBorder.Width - 2, OutBorder.Height - 2);
  OutInner.ParentBackground := False;
  OutInner.ParentColor := False;
  OutInner.Color := COLOR_CARD_SURFACE;
  OutInner.BevelOuter := bvNone;
  OutInner.Cursor := crHand;
  OutInner.OnClick := OnClickProc;
  ApplyControlRoundedCorners(OutInner, 7);

  // Dedicated Fluent Vector Icon (100% transparent, native Segoe Fluent Icons / Segoe MDL2 Assets)
  if GlyphCode > 0 then
  begin
    OutIcon := TLabel.Create(Parent);
    OutIcon.Parent := OutInner;
    OutIcon.AutoSize := False;
    OutIcon.Alignment := taCenter;
    OutIcon.SetBounds(ScaleX(16), (OutInner.Height - ScaleY(32)) div 2, ScaleX(36), ScaleY(32));
    OutIcon.Caption := Chr(GlyphCode);
    OutIcon.Font.Name := GetFluentIconFont();
    OutIcon.Font.Size := 18;
    OutIcon.Font.Color := COLOR_PRIMARY_ACCENT;
    OutIcon.Transparent := True;
    OutIcon.Cursor := crHand;
    OutIcon.OnClick := OnClickProc;
  end;

  // Dynamic Vertical Centering for Title + Subtitle Block
  if (Length(SubText) * ScaleX(6)) > (OutInner.Width - ScaleX(80)) then
    TextHeight := ScaleY(54)
  else
    TextHeight := ScaleY(38);

  TextTop := (OutInner.Height - TextHeight) div 2;
  if TextTop < ScaleY(12) then TextTop := ScaleY(12);

  OutTitleLbl := TLabel.Create(Parent);
  OutTitleLbl.Parent := OutInner;
  OutTitleLbl.SetBounds(ScaleX(62), TextTop, OutInner.Width - ScaleX(76), ScaleY(20));
  OutTitleLbl.Caption := TitleText;
  OutTitleLbl.Font.Name := FONT_FAMILY;
  OutTitleLbl.Font.Size := 10;
  OutTitleLbl.Font.Style := [fsBold];
  OutTitleLbl.Font.Color := COLOR_TEXT_PRIMARY;
  OutTitleLbl.Cursor := crHand;
  OutTitleLbl.Transparent := True;
  OutTitleLbl.OnClick := OnClickProc;

  OutSubLbl := TLabel.Create(Parent);
  OutSubLbl.Parent := OutInner;
  OutSubLbl.AutoSize := False;
  if (Length(SubText) * ScaleX(6)) > (OutInner.Width - ScaleX(80)) then
    OutSubLbl.SetBounds(ScaleX(62), TextTop + ScaleY(21), OutInner.Width - ScaleX(76), ScaleY(33))
  else
    OutSubLbl.SetBounds(ScaleX(62), TextTop + ScaleY(20), OutInner.Width - ScaleX(76), ScaleY(18));
  OutSubLbl.Caption := SubText;
  OutSubLbl.Font.Name := FONT_FAMILY;
  OutSubLbl.Font.Size := 9;
  OutSubLbl.Font.Color := COLOR_TEXT_SECONDARY;
  OutSubLbl.WordWrap := True;
  OutSubLbl.Cursor := crHand;
  OutSubLbl.Transparent := True;
  OutSubLbl.OnClick := OnClickProc;

  Result := OutInner;
end;

function CreateFluentProgressBar(Parent: TWinControl; ALeft, ATop, AWidth, AHeight: Integer; var OutTrack, OutFill: TPanel): TPanel;
begin
  OutTrack := TPanel.Create(Parent);
  OutTrack.Parent := Parent;
  OutTrack.SetBounds(ALeft, ATop, AWidth, AHeight);
  OutTrack.ParentBackground := False;
  OutTrack.ParentColor := False;
  OutTrack.Color := COLOR_CARD_SURFACE;
  OutTrack.BevelOuter := bvNone;
  ApplyControlRoundedCorners(OutTrack, 3);

  OutFill := TPanel.Create(Parent);
  OutFill.Parent := OutTrack;
  OutFill.SetBounds(0, 0, 0, OutTrack.Height);
  OutFill.ParentBackground := False;
  OutFill.ParentColor := False;
  OutFill.Color := COLOR_PRIMARY_ACCENT;
  OutFill.BevelOuter := bvNone;

  Result := OutTrack;
end;

procedure CreateFluentCaptionButtons(AForm: TForm; OnMinClick, OnCloseClick: TNotifyEvent; var OutMinBtn, OutCloseBtn: TPanel; var OutMinLbl, OutCloseLbl: TLabel);
begin
  OutCloseBtn := TPanel.Create(AForm);
  OutCloseBtn.Parent := AForm;
  OutCloseBtn.SetBounds(AForm.ClientWidth - ScaleX(46), 0, ScaleX(46), ScaleY(32));
  OutCloseBtn.ParentBackground := False;
  OutCloseBtn.ParentColor := False;
  OutCloseBtn.Color := COLOR_CANVAS_BG;
  OutCloseBtn.BevelOuter := bvNone;
  OutCloseBtn.Cursor := crHand;
  OutCloseBtn.OnClick := OnCloseClick;

  OutCloseLbl := TLabel.Create(AForm);
  OutCloseLbl.Parent := OutCloseBtn;
  OutCloseLbl.Alignment := taCenter;
  OutCloseLbl.AutoSize := False;
  OutCloseLbl.SetBounds(0, ScaleY(7), OutCloseBtn.Width, ScaleY(20));
  OutCloseLbl.Caption := '✕';
  OutCloseLbl.Font.Name := FONT_FAMILY;
  OutCloseLbl.Font.Size := 10;
  OutCloseLbl.Font.Color := COLOR_TEXT_PRIMARY;
  OutCloseLbl.Cursor := crHand;
  OutCloseLbl.Transparent := True;
  OutCloseLbl.OnClick := OnCloseClick;

  OutMinBtn := TPanel.Create(AForm);
  OutMinBtn.Parent := AForm;
  OutMinBtn.SetBounds(OutCloseBtn.Left - ScaleX(46), 0, ScaleX(46), ScaleY(32));
  OutMinBtn.ParentBackground := False;
  OutMinBtn.ParentColor := False;
  OutMinBtn.Color := COLOR_CANVAS_BG;
  OutMinBtn.BevelOuter := bvNone;
  OutMinBtn.Cursor := crHand;
  OutMinBtn.OnClick := OnMinClick;

  OutMinLbl := TLabel.Create(AForm);
  OutMinLbl.Parent := OutMinBtn;
  OutMinLbl.Alignment := taCenter;
  OutMinLbl.AutoSize := False;
  OutMinLbl.SetBounds(0, ScaleY(6), OutMinBtn.Width, ScaleY(20));
  OutMinLbl.Caption := '—';
  OutMinLbl.Font.Name := FONT_FAMILY;
  OutMinLbl.Font.Size := 10;
  OutMinLbl.Font.Color := COLOR_TEXT_PRIMARY;
  OutMinLbl.Cursor := crHand;
  OutMinLbl.Transparent := True;
  OutMinLbl.OnClick := OnMinClick;
end;

function CreateFluentModalBase(AWidth, AHeight, Radius: Integer; var OutBorder, OutInner: TPanel): TSetupForm;
var
  AForm: TSetupForm;
begin
  AForm := CreateCustomForm(AWidth, AHeight, False, True);
  ApplyWindowModernStyling(AForm, AWidth, AHeight, Radius);
  AForm.Color := COLOR_CANVAS_BG;
  AForm.Position := poScreenCenter;

  OutBorder := TPanel.Create(AForm);
  OutBorder.Parent := AForm;
  OutBorder.SetBounds(0, 0, AWidth, AHeight);
  OutBorder.ParentBackground := False;
  OutBorder.ParentColor := False;
  OutBorder.Color := COLOR_CARD_BORDER;
  OutBorder.BevelOuter := bvNone;

  OutInner := TPanel.Create(AForm);
  OutInner.Parent := OutBorder;
  OutInner.SetBounds(1, 1, AWidth - 2, AHeight - 2);
  OutInner.ParentBackground := False;
  OutInner.ParentColor := False;
  OutInner.Color := COLOR_CARD_SURFACE;
  OutInner.BevelOuter := bvNone;

  Result := AForm;
end;

procedure AttachModalKeyHandlers(AForm: TForm; OnDefClick, OnEscClick: TNotifyEvent);
var
  DefBtn, EscBtn: TButton;
begin
  if OnDefClick <> nil then
  begin
    DefBtn := TButton.Create(AForm);
    DefBtn.Parent := AForm;
    DefBtn.Default := True;
    DefBtn.Visible := False;
    DefBtn.OnClick := OnDefClick;
  end;

  if OnEscClick <> nil then
  begin
    EscBtn := TButton.Create(AForm);
    EscBtn.Parent := AForm;
    EscBtn.Cancel := True;
    EscBtn.Visible := False;
    EscBtn.OnClick := OnEscClick;
  end;
end;

