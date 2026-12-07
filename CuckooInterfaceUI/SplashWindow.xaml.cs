// Copyright (C) 2026 LobbyChen
// SPDX-License-Identifier: AGPL-3.0-only
using System;
using System.Windows;
using System.Windows.Media.Animation;

namespace CuckooInterfaceUI
{
    /// <summary>
    /// 启动画面：独立顶层窗口，覆盖 WebView2 冷启动期间的空窗。
    /// 主窗口首帧就绪后由 <see cref="FadeOutAndClose"/> 淡出。
    /// </summary>
    public partial class SplashWindow : Window
    {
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
            // 元素环缓慢旋转。
            var spin = new DoubleAnimation(0, 360, TimeSpan.FromSeconds(26))
            {
                RepeatBehavior = RepeatBehavior.Forever,
            };
            RingRotate.BeginAnimation(System.Windows.Media.RotateTransform.AngleProperty, spin);

            // 七个元素依次点亮：顺序即从左到右（火 → 岩）。
            var images = new[] { El0, El1, El2, El3, El4, El5, El6 };
            for (var i = 0; i < images.Length; i++)
            {
                var rise = new DoubleAnimation(0, 1, TimeSpan.FromMilliseconds(520))
                {
                    BeginTime = TimeSpan.FromMilliseconds(90 + i * 85),
                    EasingFunction = new CubicEase { EasingMode = EasingMode.EaseOut },
                };
                images[i].BeginAnimation(OpacityProperty, rise);
            }

            // 中心标识在元素环铺开后出现。
            var coreIn = new DoubleAnimation(0, 1, TimeSpan.FromMilliseconds(460))
            {
                BeginTime = TimeSpan.FromMilliseconds(980),
                EasingFunction = new CubicEase { EasingMode = EasingMode.EaseOut },
            };
            Core.BeginAnimation(OpacityProperty, coreIn);

            var slide = new DoubleAnimation(0, 94, TimeSpan.FromSeconds(1.15))
            {
                AutoReverse = true,
                RepeatBehavior = RepeatBehavior.Forever,
                BeginTime = TimeSpan.FromMilliseconds(1100),
                EasingFunction = new SineEase { EasingMode = EasingMode.EaseInOut },
            };
            ProgressShift.BeginAnimation(System.Windows.Media.TranslateTransform.XProperty, slide);
        }

        private void ShowStatic()
        {
            foreach (var image in new[] { El0, El1, El2, El3, El4, El5, El6 })
                image.Opacity = 1;
            Core.Opacity = 1;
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
