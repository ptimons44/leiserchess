import { strict as assert } from 'node:assert';
import { match, P } from 'ts-pattern';
import { useState } from 'react';
import { type Color, type Piece } from '@/types/board';
import { type Rotation } from '@/types/move';

type Properties = {
	piece: Piece;
	boardPerspective: Color;
	validRotations: Rotation[];
	hoverOnRotation?: (rotation?: Rotation) => void;
	selectRotation?: (rotation: Rotation) => void;
	x: number;
	y: number;
	squareSize: number;
};

export default function RotationPicker({
	piece,
	boardPerspective,
	validRotations,
	hoverOnRotation,
	selectRotation,
	x,
	y,
	squareSize,
}: Properties) {
	const [hoveredRotation, setHoveredRotation] = useState<Rotation | undefined>(undefined);
	// For hover to work properly, view box must be large
	const viewScale = 600;
	const getRotation = (rotationAngle: number): Rotation =>
		match<number, Rotation>((rotationAngle + 360) % 360)
			.with(0, () => 'nullMove')
			.with(90, () => 'R')
			.with(180, () => 'U')
			.with(270, () => 'L')
			.otherwise(() => {
				assert(false);
			});
	const insetArrowScale = 0.9;
	const boardPerspectiveOffset = match(boardPerspective)
		.with('black', () => 180)
		.with('white', () => 0)
		.exhaustive();
	const makeRotationChoice = (currentAngle: number, newAngle: number) => {
		const rotation = getRotation(newAngle - currentAngle);
		let rotationClass;
		let onMouseUp;
		let onMouseEnter;
		let onMouseLeave;
		if (rotation === undefined) {
			rotationClass = 'selectedChoice';
		} else if (validRotations.includes(rotation)) {
			rotationClass = 'rotationChoice';
			onMouseUp = () => {
				if (selectRotation !== undefined) {
					selectRotation(rotation);
				}
			};

			onMouseEnter = () => {
				setHoveredRotation(rotation);
				if (hoverOnRotation !== undefined) hoverOnRotation(rotation);
			};

			onMouseLeave = () => {
				if (hoveredRotation === rotation) {
					setHoveredRotation(undefined);
					if (hoverOnRotation !== undefined) hoverOnRotation(undefined);
				}
			};
		} else {
			rotationClass = 'invalidChoice';
		}

		return (
			<use
				key={newAngle}
				href="#rotationChoice"
				className={rotationClass}
				transform={`rotate(${newAngle} ${viewScale / 2} ${viewScale / 2})`}
				onMouseUp={onMouseUp}
				onMouseEnter={onMouseEnter}
				onMouseLeave={onMouseLeave}
			/>
		);
	};

	return match(piece)
		.with({ kind: 'monarch', laserDirection: P.select() }, (laserDirection) => {
			const currentAngle =
				(match(laserDirection)
					.with('north', () => 0)
					.with('east', () => 90)
					.with('south', () => 180)
					.with('west', () => 270)
					.exhaustive() +
					boardPerspectiveOffset) %
				360;
			return (
				<div
					style={{ width: squareSize, height: squareSize, position: 'absolute', left: x, top: y }}
				>
					<svg viewBox={`0 0 ${viewScale} ${viewScale}`} xmlns="http://www.w3.org/2000/svg">
						<defs>
							<g id="rotationChoice">
								<polygon points={`${0},${0} ${viewScale / 2},${viewScale / 2} ${viewScale},${0}`} />
								<polygon
									className="rotationInset"
									points={[
										`${viewScale / 2},${(viewScale * (1 - insetArrowScale)) / 6}`,
										`${(viewScale * (2 - insetArrowScale)) / 4},${(viewScale * (2 + insetArrowScale)) / 12}`,
										`${(viewScale * (2 + insetArrowScale)) / 4},${(viewScale * (2 + insetArrowScale)) / 12}`,
									].join(' ')}
								/>
							</g>
						</defs>
						{[0, 90, 180, 270].map((angle) => makeRotationChoice(currentAngle, angle))}
					</svg>
				</div>
			);
		})
		.with({ kind: 'pawn', mirrorDirection: P.select() }, (mirrorDirection) => {
			const currentAngle =
				(match(mirrorDirection)
					.with(['north', 'east'], () => 0)
					.with(['south', 'east'], () => 90)
					.with(['south', 'west'], () => 180)
					.with(['north', 'west'], () => 270)
					.exhaustive() +
					boardPerspectiveOffset) %
				360;
			const margin = (viewScale / 4) * (1 - insetArrowScale);
			return (
				<div
					style={{ width: squareSize, height: squareSize, position: 'absolute', left: x, top: y }}
				>
					<svg viewBox={`0 0 ${viewScale} ${viewScale}`} xmlns="http://www.w3.org/2000/svg">
						<defs>
							<g id="rotationChoice">
								<polygon
									points={`${viewScale / 2},${0} ${viewScale},${0} ${viewScale},${viewScale / 2} ${viewScale / 2},${viewScale / 2}`}
								/>
								<polygon
									className="rotationInset"
									points={[
										`${viewScale / 2 + margin},${margin}`,
										`${viewScale - margin},${margin}`,
										`${viewScale - margin},${viewScale / 2 - margin}`,
									].join(' ')}
								/>
							</g>
						</defs>
						{[0, 90, 180, 270].map((angle) => makeRotationChoice(currentAngle, angle))}
					</svg>
				</div>
			);
		})
		.exhaustive();
}
