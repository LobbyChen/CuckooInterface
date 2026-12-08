// Copyright (C) 2026 LobbyChen
// SPDX-License-Identifier: AGPL-3.0-only
using System;
using System.Windows;
using System.Windows.Media;
using System.Windows.Media.Animation;

namespace CuckooInterfaceUI
{
    /// <summary>
    /// 启动画面：独立顶层窗口，覆盖 WebView2 冷启动期间的空窗。
    /// 主窗口首帧就绪后由 <see cref="FadeOutAndClose"/> 淡出。
    ///
    /// 动效是一条横向加载条：暖白高光从左侧扫到右侧，经过的元素逐个亮起，循环播放。
    /// 参考 https://codepen.io/jiazengp/pen/dyWvxem 的“暗底纹 + 高亮副本按宽度裁剪”手法，
    /// 这里用 <see cref="RectangleGeometry"/> 裁剪亮层，并让一团柔光跟随扫描位置。
    /// </summary>
    public partial class SplashWindow : Window
    {
        /// <summary>一次扫过的时长；与参考实现一致。</summary>
        private static readonly TimeSpan SweepDuration = TimeSpan.FromSeconds(3.5);

        /// <summary>加载条内容的实际宽度，与 XAML 中 LoadingBar 的 Width 保持一致。</summary>
        private const double BarWidth = 560;

        public SplashWindow()
        {
            InitializeComponent();
            Loaded += OnLoaded;
        }

        private void OnLoaded(object sender, RoutedEventArgs e)
        {
            if (SystemParameters.ClientAreaAnimation)
                PlayIntro();
            else
                ShowStatic();
        }

        private void PlayIntro()
        {
            // 标题与加载条先淡入，随后开始扫光。
            var fadeIn = new DoubleAnimation(0, 1, TimeSpan.FromMilliseconds(420))
            {
                EasingFunction = new CubicEase { EasingMode = EasingMode.EaseOut },
            };
            Stage.BeginAnimation(OpacityProperty, fadeIn);

            // 参考实现的缓动：cubic-bezier(0.28, 0.11, 0.32, 1)，起步快、收尾稳。
            // WPF 没有 SplineEase，等价的写法是带 KeySpline 的样条关键帧。
            var ease = new KeySpline(0.28, 0.11, 0.32, 1);
            var begin = TimeSpan.FromMilliseconds(260);

            // XAML 里的 Clip 可能已被 WPF 冻结，冻结对象不能做动画；换成自己的实例。
            if (LitClip.IsFrozen)
            {
                var editable = LitClip.Clone();
                Lit.Clip = editable;
                LitClip = editable;
            }

            // 亮层裁剪宽度 0 → 整条，无限循环。
            var clip = new RectAnimationUsingKeyFrames
            {
                Duration = SweepDuration,
                RepeatBehavior = RepeatBehavior.Forever,
                BeginTime = begin,
            };
            clip.KeyFrames.Add(new LinearRectKeyFrame(new Rect(0, 0, 0, LoadingBar.Height), KeyTime.FromTimeSpan(TimeSpan.Zero)));
            clip.KeyFrames.Add(new SplineRectKeyFrame(
                new Rect(0, 0, BarWidth, LoadingBar.Height),
                KeyTime.FromTimeSpan(SweepDuration),
                ease));
            LitClip.BeginAnimation(RectangleGeometry.RectProperty, clip);

            // 扫描柔光跟随：从整条左侧之外滑到右侧之外。
            var shift = new DoubleAnimationUsingKeyFrames
            {
                Duration = SweepDuration,
                RepeatBehavior = RepeatBehavior.Forever,
                BeginTime = begin,
            };
            shift.KeyFrames.Add(new LinearDoubleKeyFrame(-Scanner.Width, KeyTime.FromTimeSpan(TimeSpan.Zero)));
            shift.KeyFrames.Add(new SplineDoubleKeyFrame(BarWidth, KeyTime.FromTimeSpan(SweepDuration), ease));
            ScannerShift.BeginAnimation(TranslateTransform.XProperty, shift);
        }

        private void ShowStatic()
        {
            // 关闭系统动画时给出“扫到一半”的静态帧，避免整条全暗看不出在加载。
            Stage.Opacity = 1;
            LitClip.Rect = new Rect(0, 0, BarWidth * 0.62, LoadingBar.Height);
            ScannerShift.X = BarWidth * 0.12;
            Scanner.Opacity = 0;
        }

        /// <summary>淡出并关闭。调用方随后可以安全地显示底层内容。</summary>
        public void FadeOutAndClose()
        {
            if (!IsVisible)
            {
                Close();
                return;
            }

            var fade = new DoubleAnimation(0, TimeSpan.FromMilliseconds(280))
            {
                EasingFunction = new CubicEase { EasingMode = EasingMode.EaseOut },
            };
            fade.Completed += (_, _) => Close();
            BeginAnimation(OpacityProperty, fade);
        }
    }
}
