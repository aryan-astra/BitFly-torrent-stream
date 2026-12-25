import React from 'react';
import { Composition } from 'remotion';
import { Walkthrough } from './Walkthrough';
import { Poster } from './Poster';

export const Root: React.FC = () => (
  <>
    <Composition
      id="Walkthrough"
      width={1920}
      height={1080}
      fps={30}
      durationInFrames={3600}
      component={Walkthrough}
    />
    <Composition
      id="Poster"
      width={1920}
      height={1080}
      fps={30}
      durationInFrames={1}
      component={Poster}
    />
  </>
);
